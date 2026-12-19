package main

import (
	"fmt"
	"math"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
)

func verifyReset(p demo.Parser) {
	drops, id, settled := 0, -1, 0
	var farthest float64
	p.RegisterEventHandler(func(events.BombDropped) { drops++ })
	p.RegisterEventHandler(func(events.FrameDone) {
		if drops == 0 {
			return
		}
		for _, w := range p.GameState().Weapons() {
			if w.Entity == nil || w.Owner != nil || w.Entity.ServerClass().Name() != "CC4" {
				continue
			}
			pos := w.Entity.Position()
			if id < 0 && pos.X > 0 && math.Abs(pos.Y-2200) < 10 {
				id = w.Entity.ID()
			}
			if id != w.Entity.ID() {
				continue
			}
			farthest = math.Max(farthest, pos.X)
			if farthest > 50 && math.Hypot(pos.X, pos.Y-2200) < 2 && math.Abs(pos.Z+129) < 4 {
				settled++
			} else {
				settled = 0
			}
		}
	})
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	fmt.Printf("C4 drops %d, maximum X %.2f, settled frames %d\n", drops, farthest, settled)
	if drops != 1 || farthest >= 80 || settled < 16 {
		panic("dropped bomb did not return to its last grounded carrier position")
	}
}
