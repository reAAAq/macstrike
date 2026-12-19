package main

import (
	"fmt"
	"math"
	"os"
	"path/filepath"
	"regexp"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
)

func verifyFeet(p demo.Parser) {
	log, err := os.ReadFile(filepath.Join(filepath.Dir(os.Args[2]), "console.log"))
	if err != nil {
		panic(err)
	}
	previews := regexp.MustCompile("Grenade preview endpoint [0-9. -]+").FindAllString(string(log), -1)
	n := 0
	p.RegisterEventHandler(func(e events.SmokeStart) {
		var x, y, z float64
		if n >= len(previews) {
			panic("missing grenade preview")
		}
		if _, err := fmt.Sscanf(previews[n], "Grenade preview endpoint %f %f %f", &x, &y, &z); err != nil {
			panic(err)
		}
		at := e.Position
		delta := math.Hypot(math.Hypot(x-at.X, y-at.Y), z-at.Z)
		nearBot := false
		for _, player := range p.GameState().Participants().Playing() {
			pos := player.Position()
			if player.IsBot && player.IsAlive() && math.Hypot(pos.X-1069, pos.Y+1011) < 2 &&
				math.Hypot(pos.X-at.X, pos.Y-at.Y) < 24 && math.Abs(pos.Z-at.Z) < 4 {
				nearBot = true
			}
		}
		fmt.Printf("Nuke smoke at %.2f %.2f %.2f, error %.3f\n", at.X, at.Y, at.Z, delta)
		if !nearBot || at.X <= 1047 || math.Abs(at.Y+997+14*float64(n)) > 2 || delta > 2 {
			panic("invalid placement or grenade passed the door, floor or predicted endpoint")
		}
		n++
	})
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	if n != 2 || len(previews) != 2 {
		panic("expected two separate throws with previews")
	}
}
