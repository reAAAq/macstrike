// Parse entire recordings independently of the Source client. Never log player identifiers.
package main

import (
	"fmt"
	"os"
	"strings"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
	st "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/sendtables"
)

func main() {
	if len(os.Args) != 2 {
		panic("usage: demo2020 match.dem")
	}
	f, err := os.Open(os.Args[1])
	if err != nil {
		panic(err)
	}
	defer f.Close()
	p := demo.NewParser(f)
	defer p.Close()
	h, err := p.ParseHeader()
	if err != nil {
		panic(err)
	}
	if h.MapName != "de_dust2" || h.Protocol != 4 {
		panic("expected Dust II protocol 4")
	}
	var classes, kills, rounds, pings, wearables int
	var plants, sites strings.Builder
	p.RegisterEventHandler(func(events.DataTablesParsed) {
		classes = len(p.ServerClasses())
		for _, c := range p.ServerClasses() {
			switch c.Name() {
			case "CPlayerPing":
				c.OnEntityCreated(func(st.Entity) { pings++ })
			case "CEconWearable":
				c.OnEntityCreated(func(st.Entity) { wearables++ })
			case "CPlantedC4":
				c.OnEntityCreated(func(ent st.Entity) {
					site := ent.PropertyValueMust("m_nBombSite").IntVal
					if site != 0 && site != 1 {
						panic("invalid bombsite ordinal")
					}
					sites.WriteByte('A' + byte(site))
				})
			}
		}
	})
	p.RegisterEventHandler(func(e events.BombPlanted) { plants.WriteRune(rune(e.Site)) })
	p.RegisterEventHandler(func(events.Kill) { kills++ })
	p.RegisterEventHandler(func(events.RoundEnd) { rounds++ })
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	fmt.Printf("protocol=%d ticks=%d classes=%d kills=%d rounds=%d pings=%d wearables=%d plants=%s sites=%s\n",
		h.NetworkProtocol, h.PlaybackTicks, classes, kills, rounds, pings, wearables, plants.String(), sites.String())
	switch h.NetworkProtocol {
	case 13772:
		if h.PlaybackTicks != 135352 || classes != 284 || kills != 180 || rounds != 24 || pings != 4 || wearables != 0 || plants.Len() != 15 || plants.String() != sites.String() {
			panic("December GOTV regression")
		}
	case 13759:
		// A POV only receives visible entities. Plant events remain global.
		if h.PlaybackTicks != 273907 || classes != 283 || kills != 219 || rounds != 30 || pings != 0 || wearables != 6 || plants.Len() != 10 {
			panic("June POV regression")
		}
	default:
		if plants.Len() == 0 || plants.String() != sites.String() {
			panic("local GOTV bombsite regression")
		}
	}
}
