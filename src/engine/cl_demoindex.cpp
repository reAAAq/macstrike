// Build full PacketEntities messages from fields received by the client,
// before prediction, interpolation or receive proxies change them.
#include "client_pch.h"
#include "cl_demoindex.h"
#include "netmessages.h"
#include "serializedentity.h"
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

void Merge( Entity &entity, RecvTable *table, SerializedEntityHandle_t base, SerializedEntityHandle_t changes )
{
	// Don't let an optional index attempt an oversized merge. Wait for the
	// next real full update if the upper bound exceeds the engine buffer.
	auto *old = reinterpret_cast<CSerializedEntity *>( base );
	auto *delta = reinterpret_cast<CSerializedEntity *>( changes );
	if ( old && old->GetFieldDataBitCount() + delta->GetFieldDataBitCount() > MAX_PACKEDENTITY_DATA * 8 )
	{
		entities.reset();
		return;
	}
	CSerializedEntity merged;
	RecvTable_MergeDeltas( table, base, changes, Handle( merged ), -1, nullptr );
	entity.fields.Swap( merged );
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
}

void BeginFrame( bool delta )
{
	if ( !delta )
		entities.reset( new Entity[MAX_EDICTS] );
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
