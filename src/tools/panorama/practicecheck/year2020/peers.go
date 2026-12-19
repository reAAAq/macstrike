package main

import (
	"fmt"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
	st "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/sendtables"
)

// Check both purchases in one uninterrupted receiver POV. The active
// weapon must be visible in both cases to rule out an empty opponent test.
func verifyPeers(p demo.Parser) {
	var markerCount, eventCount int
	p.RegisterEventHandler(func(events.DataTablesParsed) {
		for _, c := range p.ServerClasses() {
			if c.Name() == "CPlayerPing" {
				c.OnEntityCreated(func(st.Entity) { markerCount++ })
			}
		}
	})
	p.RegisterEventHandler(func(e events.GenericGameEvent) {
		if e.Name == "player_ping" {
			eventCount++
		}
	})
	seen := [2]bool{}
	shared := [2]bool{}
	private := false
	p.RegisterEventHandler(func(events.FrameDone) {
		active := p.GameState().Participants().Playing()
		if len(active) != 2 {
			return
		}
		stage := 0
		if active[0].Team != active[1].Team {
			stage = 1
		}
		class := []string{"CAK47", "CWeaponAWP"}[stage]
		id := []string{"007", "009"}[stage]
		for _, pl := range active {
			if pl.Entity == nil || pl.IsBot {
				continue
			}
			for _, weapon := range pl.Weapons() {
				if weapon == nil || weapon.Entity == nil || weapon.Entity.ServerClass().Name() != class {
					continue
				}
				seen[stage] = true
				match := pl.Entity.PropertyValueMust("csteamdata.m_iWeaponPurchasesThisMatch." + id).IntVal
				round := pl.Entity.PropertyValueMust("cslocaldata.m_iWeaponPurchasesThisRound." + id).IntVal
				shared[stage] = shared[stage] || match != 0
				private = private || round != 0
			}
		}
	})
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	fmt.Printf("rifles=%v purchases=%v private=%t markers=%d events=%d\n", seen, shared, private, markerCount, eventCount)
	if !seen[0] || !seen[1] || private || !shared[0] || shared[1] || markerCount != 3 || eventCount != 3 {
		panic("peer isolation failed")
	}
}
