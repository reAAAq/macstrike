// Check the local player's networked state in the POV demos from test_client.py --practice.
package main

import (
	"fmt"
	"log"
	"os"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
)

type state struct {
	armor  int
	helmet bool
	cash   int
}

type round struct {
	spawn, last state
}

// Order matches exercise_practice. Each restart resets the balance to 16000.
var competitive = []round{
	{state{0, false, 16000}, state{100, true, 15000}},    // 0/2, vest and helmet
	{state{100, false, 16000}, state{100, true, 15650}},  // 1/2, helmet via the buy wheel
	{state{100, true, 16000}, state{100, true, 16000}},   // 2/2
	{state{0, false, 16000}, state{0, false, 16000}},     // 0/0
	{state{0, false, 16000}, state{100, false, 15350}},   // 0/1, vest only
	{state{100, false, 16000}, state{100, false, 16000}}, // 1/1
	{state{100, true, 16000}, state{100, true, 16000}},   // 2/0, cap only affects purchases
}

func main() {
	log.SetFlags(0)
	if len(os.Args) != 3 || (os.Args[1] != "competitive" && os.Args[1] != "deathmatch") {
		log.Fatal("usage: go run . <competitive|deathmatch> <practice.dem>")
	}
	f, err := os.Open(os.Args[2])
	if err != nil {
		log.Fatal(err)
	}
	defer f.Close()
	p := demo.NewParser(f)
	defer p.Close()
	header, err := p.ParseHeader()
	if err != nil {
		log.Fatal(err)
	}
	if header.MapName != "de_dust2" {
		log.Fatalf("unexpected map %q", header.MapName)
	}

	var rounds []round
	var newRound, equipped, died, respawned bool
	p.RegisterEventHandler(func(events.RoundStart) { newRound = true })
	// Read after entity updates. A purchase event alone cannot prove how much was charged.
	p.RegisterEventHandler(func(events.FrameDone) {
		for _, pl := range p.GameState().Participants().Playing() {
			if pl.IsBot || pl.Entity == nil {
				continue
			}
			if os.Args[1] == "deathmatch" {
				if pl.Health() <= 0 && equipped {
					died = true
				} else if pl.Health() == 100 && pl.Armor() == 100 && pl.HasHelmet() {
					equipped = true
					respawned = died
				}
				continue
			}
			now := state{pl.Armor(), pl.HasHelmet(), pl.Money()}
			if newRound {
				rounds = append(rounds, round{spawn: now})
				newRound = false
			}
			if len(rounds) > 0 {
				rounds[len(rounds)-1].last = now
			}
		}
	})
	if err = p.ParseToEnd(); err != nil {
		log.Fatal(err)
	}
	if os.Args[1] == "deathmatch" {
		if !respawned {
			log.Fatalf("expected full armor before and after death (equipped=%t died=%t)", equipped, died)
		}
		fmt.Println("Deathmatch OK, 100 HP, 100 armor and helmet before and after death")
		return
	}
	if len(rounds) != len(competitive) {
		log.Fatalf("got %d rounds, expected %d", len(rounds), len(competitive))
	}
	for i, want := range competitive {
		if rounds[i] != want {
			log.Fatalf("round %d got %+v, expected %+v", i+1, rounds[i], want)
		}
		fmt.Printf("Round %d OK, %+v\n", i+1, want)
	}
}
