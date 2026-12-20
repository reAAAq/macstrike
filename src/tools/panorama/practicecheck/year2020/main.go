// Verify Dust II server and client recordings independently of the game.
package main

import (
	"fmt"
	"math"
	"os"
	"strings"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/common"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/msg"
)

func main() {
	if len(os.Args) != 3 {
		panic("usage: year2020 competitive[-plain]|deathmatch[-plain]|entities|feet|lan|decoy|notices|bots|wheel|peers|decisions|restricted trace.dem")
	}
	f, err := os.Open(os.Args[2])
	if err != nil {
		panic(err)
	}
	defer f.Close()
	p := demo.NewParser(f)
	defer p.Close()
	h, err := p.ParseHeader()
	level := "de_dust2"
	if os.Args[1] == "feet" {
		level = "de_nuke"
	}
	if err != nil || h.MapName != level {
		panic("unexpected recording level")
	}
	mode := strings.TrimSuffix(os.Args[1], "-plain")
	switch mode {
	case "decisions", "restricted":
		verifyDecisions(p, mode == "decisions")
		return
	case "bots":
		verifyBots(p)
		return
	case "peers":
		verifyPeers(p)
		return
	case "wheel":
		verifyWheel(p)
		return
	case "notices":
		verifyNotices(p)
		return
	case "decoy":
		verifyDecoy(p)
		return
	case "lan":
		verifyFriendlyFire(p)
		return
	case "feet":
		verifyFeet(p)
		return
	case "entities":
		verifyReset(p)
		return
	case "competitive", "deathmatch":
	default:
		panic("unknown 2020 recording type")
	}
	competitive := mode == "competitive"
	full, deltas := 0, 0
	p.RegisterNetMessageHandler(func(m *msg.CSVCMsg_PacketEntities) {
		if m.GetIsDelta() {
			deltas++
		} else {
			full++
		}
	})
	pairs, onMap := false, false
	p.RegisterEventHandler(func(events.FrameDone) {
		// The five arena spawns share one X per team, and one Y per pair.
		rows := make(map[int]int)
		regular := 0
		for _, pl := range p.GameState().Participants().Playing() {
			if !pl.IsBot || !pl.IsAlive() {
				continue
			}
			pos := pl.Position()
			if pos.X > -5000 && pos.Z < 1000 {
				regular++
				continue
			}
			x, flag := -11312.0, 1
			if pl.Team == common.TeamCounterTerrorists {
				x, flag = -12240, 2
			}
			if math.Abs(pos.X-x) < 16 && math.Abs(pos.Z-3594) < 24 {
				rows[int(math.Round(pos.Y))] |= flag
			}
		}
		paired := 0
		for _, mask := range rows {
			if mask == 3 {
				paired++
			}
		}
		if paired == 2 {
			pairs = true
		}
		if regular == 4 && (!competitive || pairs) {
			onMap = true
		}
	})
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	fmt.Printf("%s: two 1v1 arenas %t, four players on map %t\n", os.Args[1], pairs, onMap)
	fmt.Printf("PacketEntities: %d full, %d deltas\n", full, deltas)
	if mode != os.Args[1] && (full != 1 || deltas < 200) {
		panic("expected a single initial full update and a long chain of deltas")
	}
	if pairs != competitive || !onMap {
		os.Exit(1)
	}
}
