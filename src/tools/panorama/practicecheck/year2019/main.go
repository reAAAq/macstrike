// Verify the observed state of real Dust II recordings, independently of the
// server code that granted cash, ammunition and health.
package main

import (
	"bytes"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strconv"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/common"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
)

func require(ok bool, format string, args ...any) {
	if !ok {
		fmt.Fprintf(os.Stderr, format+"\n", args...)
		os.Exit(1)
	}
}

func main() {
	require(len(os.Args) == 3, "usage: year2019 pane|cycle|hull|sky|doors|spectator|defuse|turn|donation|economy|restore|field|weapons|grenades|rethrow|nova|healthshot|bot recording.dem")
	mode, path := os.Args[1], os.Args[2]
	f, err := os.Open(path)
	require(err == nil, "open demo: %v", err)
	defer f.Close()
	p := demo.NewParser(f)
	defer p.Close()
	header, err := p.ParseHeader()
	level := "de_dust2"
	if mode == "doors" {
		level = "de_nuke"
	}
	require(err == nil && header.MapName == level, "expected %s, got %q (%v)", level, header.MapName, err)

	tick := func() int { return p.GameState().IngameTick() }
	var thrown, ended []int
	var endHeight []float64
	var bounce int
	if mode == "sky" {
		p.RegisterEventHandler(func(events.GrenadeProjectileThrow) {
			thrown = append(thrown, tick())
		})
		p.RegisterEventHandler(func(events.GrenadeProjectileBounce) { bounce = tick() })
		p.RegisterEventHandler(func(e events.GrenadeProjectileDestroy) {
			ended = append(ended, tick())
			endHeight = append(endHeight, e.Projectile.Position().Z)
		})
	}
	var hidden, shown, dead int
	if mode == "doors" {
		p.RegisterEventHandler(func(events.FrameDone) {
			players := p.GameState().Participants().Playing()
			for _, local := range players {
				if local.IsBot || local.Position().X <= 1047 || local.Position().Z > -740 {
					continue
				}
				for _, bot := range players {
					pos := bot.Position()
					if !bot.IsBot || math.Abs(pos.X-941) > 2 || math.Abs(pos.Y+1011) > 2 {
						continue
					}
					if !bot.IsAlive() {
						if shown > 0 && dead == 0 {
							dead = tick()
						}
						continue
					}
					for _, w := range p.GameState().Weapons() {
						if w.Entity == nil || w.Entity.ServerClass().Name() != "CC4" {
							continue
						}
						mask, ok := w.Entity.PropertyValue("m_bSpottedByMask.000")
						if !ok {
							continue
						}
						bomb := mask.IntVal&(1<<(local.EntityID-1)) != 0
						if !bomb && !bot.IsSpottedBy(local) && hidden == 0 {
							hidden = tick()
						}
						if bomb && bot.IsSpottedBy(local) && hidden > 0 && shown == 0 {
							shown = tick()
						}
					}
				}
			}
		})
	}
	var observed []int
	if mode == "spectator" {
		// No kills in this test. Resolve ties in the DM ranking by entity
		// index, without assuming a particular bot or local player index.
		last := 0
		p.RegisterEventHandler(func(events.FrameDone) {
			for _, pl := range p.GameState().Participants().All() {
				if pl.IsBot || pl.Team != common.TeamSpectators || pl.Entity == nil {
					continue
				}
				value, ok := pl.Entity.PropertyValue("m_hObserverTarget")
				if !ok || value.IntVal == last {
					continue
				}
				last = value.IntVal
				var ids []int
				for _, bot := range p.GameState().Participants().Playing() {
					ids = append(ids, bot.EntityID)
				}
				if len(ids) == 16 {
					sort.Ints(ids)
					idx := sort.SearchInts(ids, last&2047)
					if idx < len(ids) && ids[idx] == last&2047 {
						observed = append(observed, idx+1)
					}
				}
			}
		})
	}
	var cycle []string
	lastClip := map[int]int{}
	var botFired, humanFired bool
	var base, roofStart int
	var stackedJump, landed, lowJump, crawled, stood bool
	var plant, defuse, finish int
	var smoke []events.SmokeStart
	he, fires, landings := 0, 0, 0
	airDuck, airborne, standing := false, false, false
	// A player demo only subscribes to a subset of game events. An HE
	// underhand throw here damages the thrower even without HeExplode.
	p.RegisterEventHandler(func(e events.PlayerHurt) {
		if e.Player != nil && !e.Player.IsBot && e.Weapon != nil && e.Weapon.Type == common.EqHE && e.HealthDamageTaken > 0 {
			he++
		}
	})
	p.RegisterEventHandler(func(events.InfernoStart) { fires++ })
	starts := map[int]int{}
	smokeSeconds := 0.0
	p.RegisterEventHandler(func(e events.SmokeStart) {
		smoke = append(smoke, e)
		starts[e.GrenadeEntityID] = tick()
	})
	p.RegisterEventHandler(func(e events.SmokeExpired) {
		if t, ok := starts[e.GrenadeEntityID]; ok {
			smokeSeconds = float64(tick()-t) / p.TickRate()
		}
	})
	kills, firstDose, maxDose := 0, 0, 0
	p.RegisterEventHandler(func(e events.Kill) {
		if e.Killer != nil && !e.Killer.IsBot && e.Victim != nil && e.Victim.Team != e.Killer.Team {
			kills++
		}
	})
	var cash, clips, augTicks []int
	var originalAWP, donatedAWP, donatedFamas, clip int
	m4Ready, m4Fired, awpShots, awpZooms, awpScoped := false, false, 0, 0, false
	// A POV recording may elide local weapon_fire events. Read the
	// networked magazines just as the Nova test does.
	augClip, awpClip := -1, -1
	var teamMoney []int
	playerID := -1
	consumed, healed, prevHP, botHeals := 0, 0, 0, 0
	doses := map[int]int{}
	botStarted := map[int]bool{}
	switchTick, returnTick, manualTick := 0, 0, 0
	var lastWeapon common.EquipmentType
	seenFull, empty := false, false
	p.RegisterEventHandler(func(events.FrameDone) {
		for _, pl := range p.GameState().Participants().Playing() {
			// The mounted Legacy schema stores the medishot stack in slot 21.
			dose := pl.AmmoLeft[21]
			before := doses[pl.UserID]
			doses[pl.UserID] = dose
			if mode == "pane" {
				if w := pl.ActiveWeapon(); w != nil && w.Type == common.EqGlock && w.Entity != nil {
					clip := w.AmmoInMagazine()
					if previous, ok := lastClip[pl.UserID]; ok && clip >= 0 && clip < previous {
						botFired = botFired || pl.IsBot
						humanFired = humanFired || !pl.IsBot
					}
					lastClip[pl.UserID] = clip
				}
				continue
			}
			if pl.IsBot {
				if (mode == "economy" || mode == "restore") && pl.Team == common.TeamTerrorists {
					if playerID < 0 && pl.Money() == 800 {
						playerID = pl.UserID
					}
					if playerID == pl.UserID && (len(teamMoney) == 0 || pl.Money() != teamMoney[len(teamMoney)-1]) {
						teamMoney = append(teamMoney, pl.Money())
					}
				}
				if before > 0 && dose == 0 && pl.Health() == 40 {
					botStarted[pl.UserID] = true
				}
				if botStarted[pl.UserID] && pl.Health() == 90 {
					botHeals++
					delete(botStarted, pl.UserID)
				}
				continue
			}
			if mode == "cycle" {
				// demoinfocs v3 does not give TAG its own equipment type.
				// Check the replicated weapon classes, including wraparound.
				if w := pl.ActiveWeapon(); w != nil && w.Entity != nil {
					name := w.Entity.ServerClass().Name()
					if name == "CKnife" || len(cycle) > 0 {
						if len(cycle) == 0 || cycle[len(cycle)-1] != name {
							cycle = append(cycle, name)
						}
					}
				}
				continue
			}
			if mode == "hull" {
				pos := pl.Position()
				if math.Abs(pos.Y-2200) > 2 {
					continue
				}
				duck, ground := pl.IsDucking(), pl.Flags().OnGround()
				if math.Abs(pos.X-80) < 2 {
					handle, ok := pl.Entity.PropertyValue("m_hGroundEntity")
					id := handle.IntVal & 2047
					if ok && ground && !duck && id > 1 && id <= 64 && math.Abs(pos.Z+57) < 2 {
						if base == 0 {
							base = id
						}
						landed = landed || stackedJump && base == id
					}
					stackedJump = stackedJump || base != 0 && !ground && duck && pos.Z > -40
				} else if landed && pos.X < 2 {
					if roofStart == 0 && duck && ground {
						roofStart = tick()
					}
					if roofStart != 0 && !crawled {
						require(duck && pos.Z < -118, "stood up or escaped the low ceiling at tick %d", tick())
						lowJump = lowJump || !ground && pos.Z > -127
						crawled = lowJump && ground && pos.X < -35
					}
					stood = stood || crawled && ground && !duck && pos.X < -35
				}
				continue
			}
			if mode == "defuse" || mode == "turn" {
				if pl.IsPlanting && plant == 0 {
					plant = tick()
				}
				if pl.IsDefusing && defuse == 0 {
					defuse = tick()
				}
				if defuse != 0 && !pl.IsDefusing && finish == 0 {
					finish = tick()
				}
				continue
			}
			if mode == "field" {
				standing = pl.Flags().OnGround() && !pl.IsDucking()
				if !pl.Flags().OnGround() {
					airborne = true
					airDuck = airDuck || pl.IsDucking()
				} else if airborne {
					if airDuck {
						landings++
					}
					airborne, airDuck = false, false
				}
			}
			if len(cash) == 0 || pl.Money() != cash[len(cash)-1] {
				cash = append(cash, pl.Money())
			}
			if mode == "donation" {
				if w := pl.ActiveWeapon(); w != nil && w.Type == common.EqAWP && w.Entity != nil {
					if originalAWP == 0 {
						originalAWP = w.Entity.ID()
					}
					require(w.Entity.ID() == originalAWP, "donation replaced the AWP")
					clip = w.AmmoInMagazine()
				}
				for _, w := range p.GameState().Weapons() {
					if w.Entity == nil || w.Owner != nil {
						continue
					}
					switch w.Type {
					case common.EqAWP:
						if w.Entity.ID() != originalAWP {
							donatedAWP = w.Entity.ID()
						}
					case common.EqFamas:
						donatedFamas = w.Entity.ID()
					}
				}
				continue
			}
			ammo := pl.AmmoLeft
			if ammo[14] == 1 && ammo[15] == 2 && ammo[16] == 1 {
				seenFull = true
			}
			empty = ammo[14]+ammo[15]+ammo[16] == 0
			if dose > 0 && before == 0 && firstDose == 0 {
				firstDose = kills
			}
			if dose > maxDose {
				maxDose = dose
			}
			if before == 1 && dose == 0 && pl.Health() == 36 {
				consumed = tick()
			}
			if consumed > 0 && healed == 0 {
				if mode == "healthshot" {
					require(pl.Health() >= prevHP && pl.Health() <= 86, "unexpected heal %d -> %d", prevHP, pl.Health())
				}
				if pl.Health() == 86 {
					healed = tick()
				}
			}
			prevHP = pl.Health()
			w := pl.ActiveWeapon()
			if w == nil {
				continue
			}
			if mode == "weapons" {
				switch w.Type {
				case common.EqM4A1:
					m4Ready = m4Ready || (w.AmmoInMagazine() == 25 && w.AmmoReserve() == 75)
					m4Fired = m4Fired || (m4Ready && w.AmmoInMagazine() == 24 && w.AmmoReserve() == 75)
				case common.EqAUG:
					if next := w.AmmoInMagazine(); next != augClip {
						if augClip >= 0 && next == augClip-1 {
							augTicks = append(augTicks, tick())
						}
						augClip = next
					}
				case common.EqAWP:
					if next := w.AmmoInMagazine(); next != awpClip {
						if awpClip >= 0 && next == awpClip-1 {
							awpShots++
						}
						awpClip = next
					}
					if pl.IsScoped() && !awpScoped {
						awpZooms++
					}
					awpScoped = pl.IsScoped()
				}
			}
			if w.Type == common.EqNova {
				clip := w.AmmoInMagazine()
				if len(clips) == 0 || clips[len(clips)-1] != clip {
					clips = append(clips, clip)
				}
				if switchTick > 0 && returnTick == 0 && clip == 5 {
					returnTick = tick()
				}
				if returnTick > 0 && manualTick == 0 && clip > 5 {
					manualTick = tick()
				}
			} else if lastWeapon == common.EqNova && len(clips) > 0 && clips[len(clips)-1] == 5 {
				switchTick = tick()
			}
			lastWeapon = w.Type
		}
	})
	require(p.ParseToEnd() == nil, "incomplete demo")
	switch mode {
	case "pane":
		log, err := os.ReadFile(filepath.Join(filepath.Dir(path), "console.log"))
		require(err == nil, "console log: %v", err)
		parts := bytes.Split(log, []byte("ent_dump test_pane"))
		require(len(parts) == 3 && bytes.Contains(parts[1], []byte("classname: func_breakable")) &&
			bytes.Contains(parts[1], []byte("health: 3")) && bytes.Contains(parts[1], []byte("bot_goto_mark")) &&
			bytes.Contains(parts[2], []byte("ent_dump: no such entity")), "the breakable did not disappear")
		require(botFired && !humanFired, "expected only the bot to fire")
		fmt.Println("bot fired and destroyed the breakable")
	case "cycle":
		fmt.Println("slot4 sequence", cycle)
		require(len(cycle) == 8, "expected a knife and seven grenade selections")
		order := []string{"CHEGrenade", "CSmokeGrenade", "CSensorGrenade"}
		for i, name := range cycle[1:] {
			require(name == order[i%len(order)], "unexpected grenade at selection %d", i+1)
		}
	case "hull":
		fmt.Printf("base entity %d, landed %t, low jump %t, crawled %t, stood %t\n", base, landed, lowJump, crawled, stood)
		require(stood, "incomplete stacked jump and low ceiling sequence")
	case "sky":
		log, err := os.ReadFile(filepath.Join(filepath.Dir(path), "console.log"))
		require(err == nil && bytes.Contains(log, []byte("Molotov bounced off sky")), "no sky contact")
		predictions := regexp.MustCompile(`Grenade preview endpoint [-.0-9]+ [-.0-9]+ ([-.0-9]+)`).FindAllSubmatch(log, -1)
		require(len(thrown) == 2 && len(ended) == 2 && fires == 0 && len(predictions) == 2, "missing air bursts or previews")
		require(bounce > thrown[1] && bounce < ended[1], "sky bounce did not precede timed removal")
		for i, start := range thrown {
			elapsed := float64(ended[i]-start) / p.TickRate()
			z, err := strconv.ParseFloat(string(predictions[i][1]), 64)
			fmt.Printf("throw %d: %.3fs, predicted Z %.2f, actual %.2f\n", i+1, elapsed, z, endHeight[i])
			require(err == nil && elapsed >= float64(i+2)-.02 && elapsed < float64(i+2)+.25, "fuse timing")
			// The demo may carry the last position a few movement ticks before removal.
			require(endHeight[i] > 400 && math.Abs(z-endHeight[i]) < 15, "air burst height mismatch")
		}
	case "doors":
		require(hidden > 0 && float64(shown-hidden) > 2*p.TickRate() && dead > shown, "radar transition failed %d %d %d", hidden, shown, dead)
		log, err := os.ReadFile(filepath.Join(filepath.Dir(path), "console.log"))
		require(err == nil, "console log: %v", err)
		closed, opened, ok := bytes.Cut(log, []byte("ent_fire door_01 open"))
		require(ok && bytes.Contains(closed, []byte("+attack")) && !bytes.Contains(closed, []byte(`with "taser"`)) && bytes.Contains(opened, []byte(`with "taser"`)), "Zeus must kill only through the open doorway")
		require(len(smoke) == 1 && smoke[0].Position.X > 1047, "smoke passed the closed door")
		var x, y, z float64
		_, rest, ok := bytes.Cut(log, []byte("Grenade preview endpoint "))
		n, _ := fmt.Sscanf(string(rest), "%f %f %f", &x, &y, &z)
		pos := smoke[0].Position
		delta := math.Hypot(math.Hypot(x-pos.X, y-pos.Y), z-pos.Z)
		fmt.Printf("hidden tick %d, visible %d, Zeus kill %d, smoke X %.2f, prediction error %.2f\n", hidden, shown, dead, pos.X, delta)
		require(ok && n == 3 && delta < 2, "smoke preview does not match the closed-door bounce")
	case "spectator":
		fmt.Println("observed DM slots", observed)
		// The automatic initial target can differ between spawns.
		require(len(observed) >= 7 && fmt.Sprint(observed[len(observed)-7:]) == "[2 3 11 14 10 5 15]", "spectator key sequence failed")
	case "donation":
		fmt.Printf("cash %v, held AWP %d (%d rounds), drops %d %d\n", cash, originalAWP, clip, donatedAWP, donatedFamas)
		require(fmt.Sprint(cash) == "[16000 11250 6500 4450]", "unexpected donation charges")
		require(originalAWP > 0 && clip == 10 && donatedAWP > 0 && donatedFamas > 0, "invalid donated weapons or weapon tuning")
	case "defuse", "turn":
		elapsed := float64(finish-defuse) / p.TickRate()
		fmt.Printf("plant tick %d, defuse tick %d, kit %.3fs\n", plant, defuse, elapsed)
		want := 5.0
		if mode == "turn" {
			want += 2
		}
		require(plant > 0 && defuse > plant && math.Abs(elapsed-want) < .25, "expected a plant and %.1fs defuse", want)
	case "restore":
		log, err := os.ReadFile(filepath.Join(filepath.Dir(path), "server.log"))
		require(err == nil, "server log: %v", err)
		before, after, found := bytes.Cut(log, []byte(`World triggered "Match_Reloaded" on "de_dust2"`))
		require(found, "no reload event")
		for _, part := range [][]byte{before, after} {
			for _, state := range []string{"enabled", "disabled"} {
				require(bytes.Count(part, []byte("Match pause is "+state)) == 1, "missing or duplicate pause %s", state)
			}
		}
		for _, line := range []string{`Team playing "CT": ALPHA`, `Team playing "TERRORIST": BRAVO`, "score 2:0 after round 2", `Team "CT" scored "3"`} {
			require(bytes.Contains(after, []byte(line)), "missing after reload: %s", line)
		}
		require(fmt.Sprint(teamMoney) == "[800 3700]", "restored T balances %v", teamMoney)
		fmt.Println("restored 2:0, pause transitions OK, T balances", teamMoney)
	case "economy":
		want := []int{800, 2700, 5100, 8350, 10750, 13650, 17050, 20450, 23850, 27250, 30500, 33400}
		require(fmt.Sprint(teamMoney) == fmt.Sprint(want), "T balances %v, expected %v", teamMoney, want)
		fmt.Println("T balances", teamMoney)
	case "grenades":
		require(fmt.Sprint(cash) == "[16000 15350 15050 14850 14650 14350]" && seenFull && empty, "cash %v, full %v, empty %v", cash, seenFull, empty)
		require(len(smoke) == 1 && math.Abs(smokeSeconds-17.46875) <= 3/p.TickRate(), "smoke duration %.5f", smokeSeconds)
		fmt.Printf("cash %v, smoke %.5f s\n", cash, smokeSeconds)
	case "rethrow":
		require(len(smoke) == 2 && empty && fmt.Sprint(cash) == "[16000 15700]", "throws %d cash %v empty %v", len(smoke), cash, empty)
		log, err := os.ReadFile(filepath.Join(filepath.Dir(path), "console.log"))
		require(err == nil, "console: %v", err)
		m := regexp.MustCompile(`Grenade preview endpoint ([-.0-9]+) ([-.0-9]+) ([-.0-9]+)`).FindSubmatch(log)
		require(len(m) == 4, "missing preview coordinates")
		for _, s := range smoke {
			for i, v := range []float64{s.Position.X, s.Position.Y, s.Position.Z} {
				exp, err := strconv.ParseFloat(string(m[i+1]), 64)
				require(err == nil && math.Abs(v-exp) < 0.2, "endpoint %v, preview %s", s.Position, m[0])
			}
		}
		fmt.Println(string(m[0]), "matched both throws")
	case "field":
		fmt.Printf("%d crouch jumps, standing %v, HE %d, fires %d, smoke %d\n", landings, standing, he, fires, len(smoke))
		require(landings == 2 && standing && he == 1 && fires == 1 && len(smoke) == 1, "incomplete field test")
	case "weapons":
		require(m4Fired, "missing M4A1-S 25/75 -> 24/75")
		require(len(augTicks) >= 9, "short AUG burst %v", augTicks)
		elapsed := float64(augTicks[len(augTicks)-1] - augTicks[0])
		require(math.Abs(elapsed-0.1*p.TickRate()*float64(len(augTicks)-1)) <= 2, "AUG fire ticks %v", augTicks)
		require(awpShots == 1 && awpZooms == 2 && awpScoped, "AWP shots %d zooms %d scoped %v", awpShots, awpZooms, awpScoped)
		fmt.Println("M4A1-S 25/75, AWP re-zoom OK, AUG ticks", augTicks)
	case "nova":
		require(fmt.Sprint(clips) == "[8 7 6 5 6 7 8]" && switchTick > 0 && returnTick > switchTick && float64(manualTick-returnTick) > 3*p.TickRate(), "clips %v, switch/return/manual %d %d %d", clips, switchTick, returnTick, manualTick)
		fmt.Println("Nova", clips, "held after switch", returnTick, manualTick)
	case "healthshot":
		seconds := float64(healed-consumed) / p.TickRate()
		require(kills >= 6 && firstDose == 3 && maxDose == 1 && consumed > 0 && math.Abs(seconds-2.5) <= 3/p.TickRate(), "kills %d grant %d max %d use %d heal %.3f", kills, firstDose, maxDose, consumed, seconds)
		fmt.Printf("%d kills, grant %d, max %d, 36 to 86 HP in %.3f s\n", kills, firstDose, maxDose, seconds)
	case "bot":
		require(botHeals > 0, "no bot consumed a dose at 40 HP and reached 90 HP")
		fmt.Println("bot heals", botHeals)
	default:
		require(false, "unknown recording kind %q", mode)
	}
}
