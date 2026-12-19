// Check the local player's networked state in the POV demos from test_client.py --practice.
package main

import (
	"fmt"
	"log"
	"os"
	"reflect"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
)

type state struct {
	armor  int
	helmet bool
	cash   int
}

// Expected consecutive states in exercise_practice order. A rejected purchase
// keeps its initial state. The two continuous wheel purchases must pay twice.
var competitive = [][]state{
	{{0, false, 16000}, {100, true, 15000}},                      // 0/2, vest and helmet
	{{100, false, 16000}, {100, true, 15650}},                    // 1/2, helmet via the buy wheel
	{{100, true, 16000}},                                         // 2/2
	{{0, false, 16000}},                                          // 0/0
	{{0, false, 16000}, {100, false, 15350}},                     // 0/1, vest only
	{{100, false, 16000}},                                        // 1/1
	{{100, true, 16000}},                                         // 2/0, cap only affects purchases
	{{0, false, 1000}, {100, false, 350}, {100, true, 0}},        // exact budget
	{{0, false, 16000}, {100, false, 15350}, {100, true, 15000}}, // Zeus present
	{{100, false, 16000}, {100, true, 15650}},                    // autobuy vesthelm
	{{0, false, 16000}},                                          // heavy armor disabled
	{{0, false, 16000}},                                          // enabled but no armor allowed
	{{0, false, 16000}},                                          // enabled but helmets disallowed
	{{0, false, 16000}, {200, true, 14750}},                      // heavy suit via wheel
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

	var rounds [][]state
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
				rounds = append(rounds, nil)
				newRound = false
			}
			if len(rounds) > 0 {
				i := len(rounds) - 1
				states := rounds[i]
				if len(states) == 0 || states[len(states)-1] != now {
					rounds[i] = append(states, now)
				}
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
		if !reflect.DeepEqual(rounds[i], want) {
			log.Fatalf("round %d got %+v, expected %+v", i+1, rounds[i], want)
		}
		fmt.Printf("Round %d OK, %+v\n", i+1, want)
	}
}
