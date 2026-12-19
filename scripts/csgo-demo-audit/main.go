// Inspect CS:GO GOTV cash changes without recording player names or Steam IDs.
package main

import (
	"fmt"
	"log"
	"os"
	"sort"

	d "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	e "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
)

func main() {
	log.SetFlags(0)
	if len(os.Args) != 2 {
		log.Fatal("usage: csgo-demo-audit match.dem")
	}
	f, err := os.Open(os.Args[1])
	if err != nil {
		log.Fatal(err)
	}
	defer f.Close()
	p := d.NewParser(f)
	defer p.Close()
	h, err := p.ParseHeader()
	if err != nil {
		log.Fatal(err)
	}
	fmt.Printf("map=%s protocol=%d header_frames=%d header_ticks=%d\n", h.MapName, h.NetworkProtocol, h.PlaybackFrames, h.PlaybackTicks)
	// Read after the frame so that cash may arrive after the round_end event.
	var prev string
	p.RegisterEventHandler(func(e.FrameDone) {
		var xs []string
		for _, pl := range p.GameState().Participants().Playing() {
			if pl.Entity != nil {
				xs = append(xs, fmt.Sprintf("%d:%d=%d", pl.Team, pl.UserID, pl.Money()))
			}
		}
		sort.Strings(xs)
		now := fmt.Sprint(xs)
		if prev != now {
			fmt.Println("money", p.GameState().IngameTick(), now)
			prev = now
		}
	})
	p.RegisterEventHandler(func(x e.RoundStart) { fmt.Println("start", p.GameState().IngameTick()) })
	p.RegisterEventHandler(func(x e.RoundEnd) { fmt.Println("end", p.GameState().IngameTick(), x.Winner, x.Reason) })
	p.RegisterEventHandler(func(x e.ItemPickup) {
		if x.Player != nil && x.Weapon != nil {
			fmt.Println("item", p.GameState().IngameTick(), x.Player.UserID, x.Weapon.String())
		}
	})
	if err = p.ParseToEnd(); err != nil {
		log.Fatal(err)
	}
	fmt.Println("parser_frame", p.CurrentFrame())
}
