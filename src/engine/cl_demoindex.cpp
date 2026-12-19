// Build full PacketEntities messages from fields received by the client,
// before prediction, interpolation or receive proxies change them.
#include "client_pch.h"
#include "cl_demoindex.h"
#include "cl_demo.h"
#include "netmessages.h"
#include "serializedentity.h"
#include <deque>
#include <map>
#include <memory>
#include <vector>

#include "tier0/memdbgon.h"

namespace DemoIndex
{
namespace
{
struct Entity
{
	int classID = -1;
	int serial = 0;
	CSerializedEntity fields;
};

std::unique_ptr<Entity[]> entities;

SerializedEntityHandle_t Handle( CSerializedEntity &fields )
{
	return reinterpret_cast<SerializedEntityHandle_t>( &fields );
}

// Full updates on a seek repeat almost the entire static baseline. Only
// count old fields that RecvTable_MergeDeltas actually carries forward.
static bool FitsPackedEntity( const CSerializedEntity *old, const CSerializedEntity *delta )
{
	const uint64 limit = MAX_PACKEDENTITY_DATA * 8;
	uint64 bits = delta->GetFieldDataBitCount();
	if ( !old || bits + old->GetFieldDataBitCount() <= limit )
		return bits <= limit;

	int j = 0;
	for ( int i = 0; i < old->GetFieldCount(); ++i )
	{
		const CFieldPath path = old->GetFieldPath( i );
		while ( j < delta->GetFieldCount() && delta->GetFieldPath( j ) < path )
			++j;
		if ( j == delta->GetFieldCount() || path < delta->GetFieldPath( j ) )
			bits += old->GetFieldDataSizeInBits( i );
	}
	return bits <= limit;
}

void Merge( Entity &entity, RecvTable *table, SerializedEntityHandle_t base, SerializedEntityHandle_t changes )
{
	auto *old = reinterpret_cast<CSerializedEntity *>( base );
	auto *delta = reinterpret_cast<CSerializedEntity *>( changes );
	if ( !FitsPackedEntity( old, delta ) )
	{
		entities.reset();
		return;
	}
	CSerializedEntity merged;
	RecvTable_MergeDeltas( table, base, changes, Handle( merged ), -1, nullptr );
	entity.fields.Swap( merged );
}

// POV recordings can refer to an old instance baseline long after the
// corresponding entity left the PVS. Keep both banks, including dormant slots.
struct Instance
{
	int bank, slot, classID;
	CSerializedEntity fields;
};

// A POV server encodes against an acknowledged frame, commonly several
// ticks behind the latest one. CL_ProcessPacketEntities needs those PVS
// masks until all subsequent deltas refer to the restored tick or later.
struct Visibility
{
	int tick, last;
	CBitVec<MAX_EDICTS> mask;
};

struct Checkpoint
{
	int serverTick;
	CSVCMsg_PacketEntities packet;
	std::deque<Instance> instances;
	size_t bytes = 0;
	bool confirmed = false;

	std::vector<Visibility> history;

	bool HasReference( int tick ) const
	{
		if ( tick == serverTick )
			return true;
		for ( const auto &saved : history )
			if ( saved.tick == tick )
				return true;
		return false;
	}

	bool SaveHistory()
	{
		auto &client = GetBaseLocalClient();
		int first = client.GetOldestTick();
		for ( CClientFrame *f = client.GetClientFrame( first ); f && f->tick_count < serverTick; f = f->m_pNext )
		{
			if ( history.size() >= MAX_CLIENT_FRAMES )
				return false;
			history.push_back( { f->tick_count, f->last_entity, f->transmit_entity } );
		}
		bytes += history.capacity() * sizeof( Visibility );
		return true;
	}

	bool SaveInstances()
	{
		bytes = packet.entity_data().size() + sizeof( Checkpoint );
		for ( int bank = 0; bank < 2; ++bank )
		{
			for ( int slot = 0; slot < MAX_EDICTS; ++slot )
			{
				auto *packed = GetBaseLocalClient().GetEntityBaseline( bank, slot );
				if ( !packed )
					continue;
				auto *fields = reinterpret_cast<CSerializedEntity *>( packed->GetPackedData() );
				if ( !fields || !packed->m_pClientClass )
					return false;
				int id = packed->m_pClientClass->m_ClassID;
				if ( id < 0 || id >= GetBaseLocalClient().m_nServerClasses ||
					 GetBaseLocalClient().GetClientClass( id ) != packed->m_pClientClass )
					return false;
				instances.emplace_back();
				auto &saved = instances.back();
				saved.bank = bank;
				saved.slot = slot;
				saved.classID = id;
				saved.fields.Copy( *fields );
				bytes += sizeof( Instance ) + 32 + fields->GetFieldCount() * 6 + Bits2Bytes( fields->GetFieldDataBitCount() );
			}
		}
		return true;
	}

	bool MatchesInstances() const
	{
		auto it = instances.begin();
		for ( int bank = 0; bank < 2; ++bank )
		{
			for ( int slot = 0; slot < MAX_EDICTS; ++slot )
			{
				auto *packed = GetBaseLocalClient().GetEntityBaseline( bank, slot );
				if ( !packed )
					continue;
				if ( it == instances.end() || it->bank != bank || it->slot != slot ||
					 GetBaseLocalClient().GetClientClass( it->classID ) != packed->m_pClientClass ||
					 !packed->GetPackedData() || !( it->fields == *reinterpret_cast<CSerializedEntity *>( packed->GetPackedData() ) ) )
					return false;
				++it;
			}
		}
		return it == instances.end();
	}

	void RestoreInstances()
	{
		auto &client = GetBaseLocalClient();
		for ( auto &saved : instances )
		{
			auto copy = g_pSerializedEntities->CopySerializedEntity( Handle( saved.fields ), __FILE__, __LINE__ );
			client.SetEntityBaseline( saved.bank, client.GetClientClass( saved.classID ), saved.slot, copy );
		}
	}
};

// Generated packets contain schema-specific field indices and never outlive
// the active demo. Recorded full tick numbers stay in the separate file cache.
std::map<int, Checkpoint> frames;
int previousTick = -1, lastFull = -1, interval = 0;
size_t used = 0;
constexpr size_t budget = 64 * 1024 * 1024;

void Thin()
{
	// Keep covering the whole match when the payload budget fills.
	bool drop = true;
	for ( auto it = frames.begin(); it != frames.end(); drop = !drop )
	{
		if ( drop )
		{
			used -= it->second.bytes;
			it = frames.erase( it );
		}
		else
			++it;
	}
	if ( interval <= INT_MAX / 2 )
		interval *= 2;
}

bool Encode( const CClientFrame &frame, CSVCMsg_PacketEntities &msg )
{
	// Use the same EnterPVS and property encoding as sv_ents_write and
	// SendTable_WritePropList. No server SendTable is needed in a client.
	std::vector<uint32> scratch( NET_MAX_PAYLOAD / sizeof( uint32 ) );
	bf_write bits( scratch.data(), scratch.size() * sizeof( uint32 ) );
	bits.SetAssertOnOverflow( false );
	int previous = -1, count = 0;
	for ( int slot = frame.transmit_entity.FindNextSetBit( 0 ); slot >= 0;
		  slot = frame.transmit_entity.FindNextSetBit( slot + 1 ) )
	{
		const auto &ent = entities[slot];
		if ( ent.classID < 0 )
			return false;
		bits.WriteUBitVar( slot - previous - 1 );
		bits.WriteOneBit( 0 );
		bits.WriteOneBit( 1 );
		bits.WriteUBitLong( ent.classID, GetBaseLocalClient().m_nServerClassBits );
		bits.WriteUBitLong( ent.serial, NUM_NETWORKED_EHANDLE_SERIAL_NUMBER_BITS );

		CDeltaBitsWriter paths( &bits );
		for ( int i = 0; i < ent.fields.GetFieldCount(); ++i )
			paths.WritePropIndex( ent.fields.GetFieldPath( i ) );
		paths.Finish();
		if ( ent.fields.GetFieldDataBitCount() )
			bits.WriteBits( ent.fields.GetFieldData(), ent.fields.GetFieldDataBitCount() );
		if ( bits.IsOverflowed() )
			return false;
		previous = slot;
		++count;
	}
	if ( !count )
		return false;
	msg.set_updated_entries( count );
	msg.set_delta_from( -1 );
	msg.set_is_delta( false );
	msg.set_entity_data( scratch.data(), bits.GetNumBytesWritten() );
	return true;
}
}

void Close()
{
	entities.reset();
	frames.clear();
	used = 0;
	interval = 0;
	previousTick = lastFull = -1;
}

int Before( int target )
{
	auto it = frames.lower_bound( target );
	while ( it != frames.begin() )
	{
		--it;
		if ( it->second.confirmed )
			return it->first;
	}
	return -1;
}

const CSVCMsg_PacketEntities &BeginFrame( const CSVCMsg_PacketEntities &wire, int tick, bool resume )
{
	if ( resume && wire.is_delta() )
	{
		auto it = frames.find( tick );
		if ( it != frames.end() && it->second.confirmed &&
			 it->second.serverTick == GetBaseLocalClient().GetServerTickCount() )
		{
			entities.reset( new Entity[MAX_EDICTS] );
			return it->second.packet;
		}
	}
	if ( !wire.is_delta() )
		entities.reset( new Entity[MAX_EDICTS] );
	return wire;
}

void RestoreHistory( const CSVCMsg_PacketEntities &msg )
{
	// Called after the full-update purge, before appending the current frame.
	// The identity check excludes ordinary network and recorded full frames.
	if ( frames.empty() )
		return;
	auto &client = GetBaseLocalClient();
	auto it = frames.find( g_pClientDemoPlayer->GetPacketTick() );
	if ( it == frames.end() || &it->second.packet != &msg )
		return;
	for ( const auto &saved : it->second.history )
	{
		auto *frame = client.AllocateAndInitFrame( saved.tick );
		frame->last_entity = saved.last;
		frame->transmit_entity = saved.mask;
		client.AddClientFrame( frame );
	}
}

void EndFrame( const CSVCMsg_PacketEntities &msg, int tick, const CClientFrame *frame )
{
	if ( !frame )
	{
		entities.reset();
		return;
	}

	// Publish only after confirming the next delta has a usable reference.
	auto prev = frames.find( previousTick );
	if ( prev != frames.end() && !prev->second.confirmed )
	{
		if ( tick > previousTick && msg.is_delta() && prev->second.HasReference( msg.delta_from() ) )
			prev->second.confirmed = true;
		else
		{
			used -= prev->second.bytes;
			frames.erase( prev );
			lastFull = -1;
		}
	}
	int prior = previousTick;
	previousTick = tick;
	if ( !msg.is_delta() )
	{
		auto it = frames.find( tick );
		if ( it != frames.end() && &it->second.packet == &msg )
		{
			it->second.RestoreInstances();
			DevMsg( "Demo index: restored tick %d, %d entities, %d baselines\n",
					tick, msg.updated_entries(), int( it->second.instances.size() ) );
		}
		lastFull = tick;
		if ( !interval )
			interval = MAX( 1, TIME_TO_TICKS( 2.0f ) );
		return;
	}

	if ( !entities || tick <= prior || tick < 0 )
		return;

	// Thinning preserves real packet ticks, which need not be exact
	// multiples of the new interval. Check retained ticks before applying
	// the spacing rule. Replaying an indexed range must not thin it again.
	if ( !frames.empty() && tick <= frames.rbegin()->first )
	{
		auto it = frames.find( tick );
		if ( it == frames.end() )
			return;
		lastFull = tick;
		// Reaching the next checkpoint through ordinary deltas after a seek
		// should reproduce every bit of the first sequential pass.
		if ( developer.GetInt() )
		{
			CSVCMsg_PacketEntities check;
			const auto &saved = it->second;
			bool same = frame->tick_count == saved.serverTick && Encode( *frame, check ) &&
				check.updated_entries() == saved.packet.updated_entries() &&
				check.entity_data() == saved.packet.entity_data() && saved.MatchesInstances();
			DevMsg( "Demo index: %s tick %d\n", same ? "verified" : "mismatch at", tick );
		}
		return;
	}
	if ( int64( tick ) - lastFull < interval )
		return;
	lastFull = tick;
	auto &entry = frames[tick];
	entry.serverTick = frame->tick_count;
	if ( !Encode( *frame, entry.packet ) || !entry.SaveInstances() || !entry.SaveHistory() || entry.bytes > budget )
	{
		frames.erase( tick );
		return;
	}
	used += entry.bytes;
	DevMsg( "Demo index: generated tick %d, %d entities, %d baselines\n",
			tick, entry.packet.updated_entries(), int( entry.instances.size() ) );
	while ( used > budget )
		Thin();
}

void Enter( int slot, int classID, int serial, RecvTable *table,
	SerializedEntityHandle_t baseline, SerializedEntityHandle_t changes )
{
	if ( !entities )
		return;
	auto &entity = entities[slot];
	entity.classID = classID;
	entity.serial = serial;
	Merge( entity, table, baseline, changes );
}

void Update( int slot, RecvTable *table, SerializedEntityHandle_t changes )
{
	if ( !entities || !reinterpret_cast<CSerializedEntity *>( changes )->GetFieldCount() )
		return;
	auto &entity = entities[slot];
	if ( entity.classID < 0 )
	{
		entities.reset();
		return;
	}
	Merge( entity, table, Handle( entity.fields ), changes );
}
}
