package main

import (
	"fmt"
	"math"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
)

// Compare actual team events in the POV recording. The test player is
// stationary and looks down at the same point for both aimed pings.
func verifyWheel(p demo.Parser) {
	count := 0
	var aimed [3]float64
	p.RegisterEventHandler(func(e events.GenericGameEvent) {
		if e.Name != "player_ping" {
			return
		}
		d := e.Data
		sender := p.GameState().Participants().ByUserID()[int(d["userid"].GetValShort())]
		if sender == nil || sender.IsBot || d["urgent"].GetValBool() {
			panic("invalid wheel ping sender or urgency")
		}
		eyes := sender.PositionEyes()
		at := [3]float64{float64(d["x"].GetValFloat()), float64(d["y"].GetValFloat()), float64(d["z"].GetValFloat())}
		self := int(d["entityid"].GetValShort()) == sender.EntityID
		switch count {
		case 0, 4:
			if self || at[2] >= eyes.Z {
				panic("expected the aimed marker below the crosshair origin")
			}
			if count == 0 {
				aimed = at
			} else if aimed != at {
				panic("ordinary and wheel pings hit different points")
			}
		case 1, 2, 3:
			// POV view offsets are quantized in the recording.
			if !self || math.Hypot(at[0]-eyes.X, at[1]-eyes.Y) > 0.5 || math.Abs(at[2]-eyes.Z-16) > 0.5 {
				panic("expected a marker above the sender")
			}
		}
		count++
	})
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	if count != 5 {
		panic(fmt.Sprintf("expected five team markers, got %d", count))
	}
	fmt.Printf("Matched both aimed pings at %.2f %.2f %.2f and three sender markers\n", aimed[0], aimed[1], aimed[2])
}
