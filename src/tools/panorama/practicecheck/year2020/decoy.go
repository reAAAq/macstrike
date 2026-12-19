package main

import (
	"fmt"
	"math"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/common"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
)

func verifyDecoy(p demo.Parser) {
	type blastTarget struct{ tick, slot int }
	var blasts, hits []blastTarget
	// decoy_detonate is not guaranteed to reach the recording. The projectile
	// itself disappears in the update that reports the end of its burst.
	var launches []int
	p.RegisterEventHandler(func(e events.GrenadeProjectileThrow) {
		if e.Projectile.WeaponInstance.Type != common.EqDecoy {
			panic("unexpected projectile during decoy test")
		}
		launches = append(launches, p.GameState().IngameTick())
	})
	p.RegisterEventHandler(func(e events.GrenadeProjectileDestroy) {
		tick := p.GameState().IngameTick()
		at := e.Projectile.Position()
		if math.Hypot(at.X-24, at.Y-2200) > 5 || math.Abs(at.Z+128) > 4 {
			panic("decoy left the controlled test location")
		}
		thrower := e.Projectile.Thrower
		if thrower == nil || thrower.Team != common.TeamCounterTerrorists || thrower.IsBot {
			panic("expected a human CT to throw the decoy")
		}
		for _, pl := range p.GameState().Participants().Playing() {
			pos := pl.Position()
			if pl.EntityID == 2 && pl.IsBot && pl.Team == common.TeamCounterTerrorists && pl.IsAlive() &&
				math.Hypot(pos.X-at.X, pos.Y-at.Y) <= 10 && math.Abs(pos.Z-at.Z) < 6 {
				blasts = append(blasts, blastTarget{tick, pl.EntityID})
				fmt.Printf("decoy at %.1f %.1f %.1f, CT bot %d, tick %d\n", at.X, at.Y, at.Z, pl.EntityID, tick)
				return
			}
		}
		panic("no CT bot at the decoy")
	})
	p.RegisterEventHandler(func(e events.PlayerHurt) {
		if e.Player != nil && e.Player.IsBot && e.Player.Team == common.TeamCounterTerrorists && e.HealthDamage > 0 {
			hits = append(hits, blastTarget{p.GameState().IngameTick(), e.Player.EntityID})
			fmt.Printf("bot damage %d at %d\n", e.HealthDamage, p.GameState().IngameTick())
		}
	})
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	if len(launches) != 2 || len(blasts) != 2 || len(hits) != 1 || hits[0] != blasts[1] {
		panic("expected friendly decoy damage only on the second blast")
	}
	for i, blast := range blasts {
		if float64(blast.tick-launches[i])/p.TickRate() < 15 {
			panic("decoy did not complete the firing sequence")
		}
	}
}
