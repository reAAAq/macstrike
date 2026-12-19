package main

import (
	"fmt"
	"math"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
	st "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/sendtables"
)

// Compare actual team events in the POV recording. The test player is
// stationary and looks down at the same point for both aimed pings.
func verifyWheel(p demo.Parser) {
	count, markers, selfMarkers := 0, 0, 0
	const invalid = (1 << 21) - 1
	var last st.Entity
	lastStart, lastEnd, owner, matched := 0, 0, 0, 0
	p.RegisterEventHandler(func(events.DataTablesParsed) {
		for _, c := range p.ServerClasses() {
			if c.Name() != "CPlayerPing" {
				continue
			}
			c.OnEntityCreated(func(ent st.Entity) {
				markers++
				last = ent
				lastStart = p.GameState().IngameTick()
				lastEnd = 0
				owner = ent.PropertyValueMust("m_hPlayer").IntVal & 2047
				target := ent.PropertyValueMust("m_hPingedEntity").IntVal
				if target != invalid && target&2047 == owner {
					selfMarkers++
				}
				if ent.PropertyValueMust("m_iType").IntVal != 0 || ent.PropertyValueMust("m_bUrgent").IntVal != 0 {
					panic("unexpected marker type or urgency")
				}
				ent.OnDestroy(func() {
					if last == ent {
						lastEnd = p.GameState().IngameTick()
					}
				})
			})
		}
	})
	p.RegisterEventHandler(func(events.FrameDone) {
		if last == nil || lastEnd != 0 || matched == markers {
			return
		}
		for _, pl := range p.GameState().Participants().Playing() {
			if !pl.IsBot && pl.EntityID == owner && pl.Entity != nil && pl.Entity.PropertyValueMust("m_hPlayerPing").IntVal&2047 == last.ID() {
				matched++
			}
		}
	})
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
	lifetime := float64(lastEnd-lastStart) / p.TickRate()
	if markers != 5 || selfMarkers != 3 || matched != 5 || math.Abs(lifetime-6) > .1 {
		panic(fmt.Sprintf("markers %d, self %d, linked %d, final lifetime %.3fs", markers, selfMarkers, matched, lifetime))
	}
	if count != 5 {
		panic(fmt.Sprintf("expected five team markers, got %d", count))
	}
	fmt.Printf("Matched both aimed pings at %.2f %.2f %.2f and three sender markers\n", aimed[0], aimed[1], aimed[2])
}
