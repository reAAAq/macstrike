package main

import (
	"fmt"
	"math"

	"github.com/golang/geo/r3"
	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/common"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/constants"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
	st "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/sendtables"
)

// Check the player_death fields decoded independently from the recorded packets.
func verifyNotices(p demo.Parser) {
	type flags struct{ noScope, blind, smoke bool }
	want := []flags{
		{noScope: true},
		{},
		{noScope: true, blind: true},
		{noScope: true, smoke: true},
		{noScope: true, blind: true, smoke: true},
	}
	// A victim's last player update can precede bot_place in a POV demo.
	// Match the separately replicated death position by tick and entity.
	type death struct{ tick, victim int }
	type notice struct {
		flags
		death
		shooter  r3.Vector
		distance float64
	}
	var got []notice
	var shots []int
	p.RegisterEventHandler(func(e events.WeaponFire) {
		if e.Shooter != nil && !e.Shooter.IsBot && e.Weapon != nil && e.Weapon.Type == common.EqAWP {
			shots = append(shots, p.GameState().IngameTick())
		}
	})
	origins := make(map[death]r3.Vector)
	p.RegisterEventHandler(func(events.DataTablesParsed) {
		p.ServerClasses().FindByName("CCSRagdoll").OnEntityCreated(func(ent st.Entity) {
			ent.OnCreateFinished(func() {
				victim := ent.PropertyValueMust("m_hPlayer").IntVal & constants.EntityHandleIndexMask
				origins[death{p.GameState().IngameTick(), victim}] = ent.PropertyValueMust("m_vecRagdollOrigin").VectorVal
			})
		})
	})
	smokes, flashes := 0, 0
	// First-person recordings can omit flashbang_detonate. Verify the
	// replicated projectile and the shooter's actual flash state instead.
	p.RegisterEventHandler(func(e events.GrenadeProjectileThrow) {
		if e.Projectile.WeaponInstance.Type == common.EqFlash {
			flashes++
		}
	})
	p.RegisterEventHandler(func(events.SmokeStart) { smokes++ })
	p.RegisterEventHandler(func(e events.Kill) {
		if e.Killer == nil || e.Killer.IsBot || e.Victim == nil || e.Killer.Team == e.Victim.Team {
			return
		}
		if e.Weapon == nil || e.Weapon.Type != common.EqAWP {
			panic("expected AWP kill")
		}
		if e.Killer.IsBlinded() != e.AttackerBlind {
			panic("flash state differs from player_death")
		}
		got = append(got, notice{
			flags{e.NoScope, e.AttackerBlind, e.ThroughSmoke},
			death{p.GameState().IngameTick(), e.Victim.EntityID},
			e.Killer.Position(), float64(e.Distance),
		})
	})
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	if len(shots) != len(want) {
		panic(fmt.Sprintf("expected five AWP shots, got %d", len(shots)))
	}
	if len(got) != len(want) || smokes != 1 || flashes != 2 {
		panic(fmt.Sprintf("expected 5 kills, 2 flashbangs and 1 smoke, got %d, %d, %d", len(got), flashes, smokes))
	}
	for i, entry := range got {
		if entry.tick != shots[i] || (i > 0 && entry.victim != got[i-1].victim) {
			panic(fmt.Sprintf("shot %d did not kill the same target on the firing tick", i+1))
		}
		origin, ok := origins[entry.death]
		metres := entry.shooter.Distance(origin) * 0.0254
		fmt.Printf("kill %d: %+v, event %.3fm, positions %.3fm\n", i+1, entry.flags, entry.distance, metres)
		// bot_place at zero pitch moves the victim PLAYER_USE_RADIUS units forward.
		if !ok || entry.flags != want[i] || math.IsNaN(entry.distance) || math.IsNaN(metres) ||
			math.Abs(entry.distance-metres) > 0.05 || math.Abs(metres-80*0.0254) > 0.05 {
			panic(fmt.Sprintf("incorrect notice %d, expected %+v at 2.032m", i+1, want[i]))
		}
	}
}
