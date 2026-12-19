package main

import (
	"fmt"
	"math"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/common"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
)

// Track the three identical throws in the dedicated server recording. The
// third has no live attacker at detonation, so keep the original slot.
func verifyFriendlyFire(p demo.Parser) {
	var throws, blasts, hits, damage []int
	switched, left := -1, -1
	tick := func() int { return p.GameState().IngameTick() }
	p.RegisterEventHandler(func(e events.GrenadeProjectileThrow) {
		thrower := e.Projectile.Thrower
		if thrower == nil || thrower.EntityID != 4 || thrower.IsBot || thrower.Team != common.TeamCounterTerrorists {
			panic("unexpected HE thrower or launch team")
		}
		throws = append(throws, tick())
	})
	p.RegisterEventHandler(func(e events.HeExplode) {
		blasts = append(blasts, tick())
		fmt.Printf("HE tick %d at %.1f %.1f %.1f\n", tick(), e.Position.X, e.Position.Y, e.Position.Z)
	})
	p.RegisterEventHandler(func(e events.PlayerTeamChange) {
		if e.Player != nil && e.Player.EntityID == 4 && !e.IsBot && e.OldTeam == common.TeamCounterTerrorists && e.NewTeam == common.TeamTerrorists {
			switched = tick()
		}
	})
	p.RegisterEventHandler(func(e events.PlayerDisconnected) {
		if e.Player != nil && e.Player.EntityID == 4 && !e.Player.IsBot {
			left = tick()
		}
	})
	p.RegisterEventHandler(func(e events.PlayerHurt) {
		pl := e.Player
		if pl == nil || !pl.IsBot || pl.Team != common.TeamCounterTerrorists || pl.EntityID != 2 {
			return
		}
		pos := pl.Position()
		if math.Hypot(pos.X-80, pos.Y-2200) > 3 {
			panic("target outside the controlled test location")
		}
		if e.Health+e.HealthDamage != 100 || e.Armor != 0 {
			panic("expected unarmored teammate at full health before blast")
		}
		hits = append(hits, tick())
		damage = append(damage, e.HealthDamage)
	})
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	fmt.Printf("throws %v, HE events %v, team change %d, disconnect %d, hit ticks %v, teammate damage %v\n",
		throws, blasts, switched, left, hits, damage)
	// The legacy HE event requires a live thrower. Its absence after a disconnect
	// is expected. The target's player_hurt event still records the damage.
	if len(throws) != 3 || len(hits) != 3 || len(blasts) < 2 || blasts[0] != hits[0] || blasts[1] != hits[1] ||
		switched <= throws[1] || switched >= hits[1] || left <= throws[2] || left >= hits[2] {
		panic("missing team change or disconnect between release and HE damage")
	}
	for i, tick := range throws {
		seconds := float64(hits[i]-tick) / p.TickRate()
		if seconds < 1.45 || seconds > 1.85 {
			panic("unexpected HE fuse interval")
		}
	}
	// BodyTarget samples 70–100% of eye height. At this distance that
	// gives approximately 76–82 raw damage before the 0.25 multiplier.
	for _, hp := range damage {
		if hp < 18 || hp > 21 {
			panic("expected quarter HE damage on all three throws")
		}
	}
}
