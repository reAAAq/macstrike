package main

import (
	"fmt"
	"math"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
)

// Check outcomes from networked game state, independently of decision counters.
// Drop discontinuities such as respawns when accumulating travel distance.
func verifyBots(p demo.Parser) {
	last := make(map[int][2]float64)
	travel := make(map[int]float64)
	clips := make(map[int64]int)
	rounds, shots, hits, kills := 0, 0, 0, 0
	p.RegisterEventHandler(func(events.FrameDone) {
		for _, bot := range p.GameState().Participants().Playing() {
			if !bot.IsBot || bot.Entity == nil || !bot.IsAlive() {
				delete(last, bot.EntityID)
				continue
			}
			if weapon := bot.ActiveWeapon(); weapon != nil && weapon.Entity != nil {
				id, clip := weapon.UniqueID(), weapon.AmmoInMagazine()
				if old, ok := clips[id]; ok && clip >= 0 && clip < old {
					rounds += old - clip
				}
				clips[id] = clip
			}
			pos := bot.Position()
			if prev, ok := last[bot.EntityID]; ok {
				d := math.Hypot(pos.X-prev[0], pos.Y-prev[1])
				if d < 64 {
					travel[bot.EntityID] += d
				}
			}
			last[bot.EntityID] = [2]float64{pos.X, pos.Y}
		}
	})
	p.RegisterEventHandler(func(e events.WeaponFire) {
		if e.Shooter != nil && e.Shooter.IsBot {
			shots++
		}
	})
	p.RegisterEventHandler(func(e events.PlayerHurt) {
		if e.Attacker != nil && e.Attacker.IsBot && e.Player != nil && e.Player.IsBot && e.Player.Team != e.Attacker.Team {
			hits++
		}
	})
	p.RegisterEventHandler(func(e events.Kill) {
		if e.Killer != nil && e.Killer.IsBot && e.Victim != nil && e.Victim.Team != e.Killer.Team {
			kills++
		}
	})
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	moving := 0
	for _, distance := range travel {
		if distance > 200 {
			moving++
		}
	}
	fmt.Printf("DM GOTV: %d bots moved over 200 units, %d rounds spent, %d shots, %d hits, %d kills\n", moving, rounds, shots, hits, kills)
	if moving < 4 || rounds == 0 || shots == 0 || hits == 0 || kills == 0 {
		panic("missing movement or combat in live recording")
	}
}
