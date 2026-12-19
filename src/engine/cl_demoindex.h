// In-memory PacketEntities checkpoints for ordinary file playback.
#pragma once

#include "dt_recv_eng.h"

class CClientFrame;
class CSVCMsg_PacketEntities;

namespace DemoIndex
{
void Close();
void BeginFrame( bool delta );
void Enter( int slot, int classID, int serial, RecvTable *table,
	SerializedEntityHandle_t baseline, SerializedEntityHandle_t changes );
void Update( int slot, RecvTable *table, SerializedEntityHandle_t changes );
}
