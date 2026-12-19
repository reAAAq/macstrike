#ifndef CS_MATCH_TOTALS_H
#define CS_MATCH_TOTALS_H
#pragma once

// DT_CSPlayerResource in client 1216. Keep the per-round source arrays,
// server totals and client receive arrays in lockstep.
#define CS_ROUND_COUNTERS(X) \
	X(Kills) X(Damage) X(EquipmentValue) X(KillReward) X(LiveTime) \
	X(Deaths) X(Assists) X(HeadShotKills) X(Objective) X(CashEarned) \
	X(UtilityDamage) X(EnemiesFlashed)

#define CS_MATCH_COUNTERS(X) \
	CS_ROUND_COUNTERS(X) X(3k) X(4k) X(5k)

#endif
