// Verify server state in the isolated recordings, independently of console output.
package main

import (
	"fmt"
	"math"
	"os"
	"strconv"

	demo "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/events"
	"github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/msg"
	st "github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/sendtables"
	"google.golang.org/protobuf/proto"
)

func main() {
	if len(os.Args) != 4 {
		panic("usage: entities2020 A|B 64|128 stage.dem")
	}
	site := os.Args[1]
	rate, err := strconv.Atoi(os.Args[2])
	if err != nil || (rate != 64 && rate != 128) || (site != "A" && site != "B") {
		panic("unknown stage")
	}
	f, err := os.Open(os.Args[3])
	if err != nil {
		panic(err)
	}
	defer f.Close()
	// The POV command tick can repeat or skip under load. Use the actual
	// net_Tick in the entity packet for server-side lifetimes.
	config := demo.DefaultParserConfig
	config.AdditionalNetMessageCreators = map[int]demo.NetMessageCreator{
		4: func() proto.Message { return new(msg.CNETMsg_Tick) },
	}
	p := demo.NewParserWithConfig(f, config)
	serverTick := 0
	p.RegisterNetMessageHandler(func(m *msg.CNETMsg_Tick) { serverTick = int(m.GetTick()) })
	defer p.Close()
	h, err := p.ParseHeader()
	if err != nil || h.MapName != "de_dust2" {
		panic("expected Dust II")
	}
	var planted, ordinal string
	var chargeID, markedID, markers int
	var explosion, burn, delay, landingHealth, deaths int
	rebought, recharged := false, false
	tasers, cooldown, heavy := 0, 0, false
	var fired float32
	var resources st.Entity
	dropped := map[string]bool{}
	weapons := map[int]st.Entity{}
	p.RegisterEventHandler(func(events.DataTablesParsed) {
		for _, c := range p.ServerClasses() {
			name := c.Name()
			switch name {
			case "CCSPlayerResource":
				c.OnEntityCreated(func(ent st.Entity) { resources = ent })
			case "CPlayerPing":
				c.OnEntityCreated(func(ent st.Entity) {
					markers++
					markedID = ent.PropertyValueMust("m_hPingedEntity").IntVal & 2047
				})
			case "CPlantedC4":
				c.OnEntityCreated(func(ent st.Entity) {
					chargeID = ent.ID()
					ordinal += string(rune('A' + ent.PropertyValueMust("m_nBombSite").IntVal))
				})
			case "CInferno":
				c.OnEntityCreated(func(ent st.Entity) {
					burn = ent.PropertyValueMust("m_nFireEffectTickBegin").IntVal
				})
			case "CBaseCSGrenadeProjectile":
				c.OnEntityCreated(func(ent st.Entity) {
					start := 0
					ent.Property("m_nExplodeEffectTickBegin").OnUpdate(func(v st.PropertyValue) {
						if v.IntVal > 0 {
							start = v.IntVal
							explosion = v.IntVal
						}
					})
					ent.OnDestroy(func() {
						if start != 0 {
							delay = serverTick - start
							if ent.PropertyValueMust("m_nExplodeEffectIndex").IntVal <= 0 || ent.PropertyValueMust("m_vecExplodeEffectOrigin").VectorVal.Norm() == 0 {
								panic("missing explosion particle or position")
							}
						}
					})
				})
			case "CWeaponTaser", "CWeaponGlock", "CAK47":
				c.OnEntityCreated(func(ent st.Entity) {
					weapons[ent.ID()] = ent
					ent.OnDestroy(func() { delete(weapons, ent.ID()) })
					if name == "CWeaponTaser" {
						tasers++
						empty := 0
						ent.Property("m_iClip1").OnUpdate(func(v st.PropertyValue) {
							// SendPropIntWithMinusOneFlag adds one on the wire.
							if v.IntVal == 1 {
								empty = serverTick
							} else if v.IntVal == 2 && empty > 0 && fired > 0 {
								// PrimaryAttack runs on the shooter's tick base. Charge
								// completion runs on the simulation clock, so use the
								// replicated fire time rather than the enclosing packet.
								start := int(math.Round(float64(fired) * float64(rate)))
								recharged = serverTick-start == rate
							}
						})
						ent.Property("m_fFireTime").OnUpdate(func(v st.PropertyValue) {
							if v.FloatVal > 0 {
								fired = v.FloatVal
							}
						})
					}
				})
			}
		}
	})
	p.RegisterEventHandler(func(e events.BombPlanted) { planted += string(rune(e.Site)) })
	p.RegisterEventHandler(func(e events.Kill) {
		if e.Victim != nil && !e.Victim.IsBot {
			deaths++
		}
	})
	bought, reset, lifetime, ended := false, false, false, false
	p.RegisterEventHandler(func(events.FrameDone) {
		for _, pl := range p.GameState().Participants().Playing() {
			if pl.IsBot || pl.Entity == nil {
				continue
			}
			ent := pl.Entity
			count := func(id int) int {
				return ent.PropertyValueMust(fmt.Sprintf("cslocaldata.m_iWeaponPurchasesThisRound.%03d", id)).IntVal
			}
			purchased := func(id int) int {
				return ent.PropertyValueMust(fmt.Sprintf("csteamdata.m_iWeaponPurchasesThisMatch.%03d", id)).IntVal
			}
			// A POV can omit the server-only fall event. Measure the actual
			// landing before buying and before the second move to a site.
			pos := pl.Position()
			if count(7) == 0 && pos.X < -1400 && pos.Y > 2700 && pos.Z < 20 {
				landingHealth = pl.Health()
			}
			if count(31) == 2 && purchased(31) == 1 {
				rebought = true
			}
			if count(7) == 0 && purchased(7) == 0 {
				reset = true
			}
			if count(7) == 1 && purchased(7) == 1 && count(31) == 1 && purchased(31) == 1 && count(51) == 1 && purchased(51) == 1 {
				bought = true
			}
			if value := ent.PropertyValueMust("m_nHeavyAssaultSuitCooldownRemaining").IntVal; value > cooldown {
				cooldown = value
			}
			if count(52) == 1 && purchased(52) == 1 && ent.PropertyValueMust("m_bHasHeavyArmor").IntVal != 0 {
				heavy = true
			}
			if resources != nil {
				start := resources.PropertyValueMust(fmt.Sprintf("m_iLifetimeStart.%03d", pl.EntityID)).IntVal
				end := resources.PropertyValueMust(fmt.Sprintf("m_iLifetimeEnd.%03d", pl.EntityID)).IntVal
				if start >= 0 && end == -1 {
					lifetime = true
				}
				if deaths > 0 && end >= start && start >= 0 {
					ended = true
				}
			}
		}
		if deaths > 0 {
			for _, wep := range weapons {
				if wep.PropertyValueMust("m_hOwner").IntVal == (1<<21)-1 {
					dropped[wep.ServerClass().Name()] = true
				}
			}
		}
	})
	if err := p.ParseToEnd(); err != nil {
		panic(err)
	}
	fmt.Printf("plant=%s/%s hp=%d death=%d lifetime=%t/%t reset=%t bought=%t HE=%d delay=%d inferno=%d Zeus=%.3f count=%d rebought=%t recharged=%t heavy=%t/%d dropped=%v\n", planted, ordinal, landingHealth, deaths, lifetime, ended, reset, bought, explosion, delay, burn, fired, tasers, rebought, recharged, heavy, cooldown, dropped)
	if markers != 1 || chargeID == 0 || markedID != chargeID {
		panic(fmt.Sprintf("wrong planted C4 target: markers=%d target=%d bomb=%d", markers, markedID, chargeID))
	}
	if planted != site || ordinal != site || deaths != 1 || !reset || !bought || !lifetime || !ended {
		panic("plant, purchase or lifetime regression")
	}
	if !dropped["CWeaponGlock"] || dropped["CAK47"] || dropped["CWeaponTaser"] != (site == "B") {
		panic("death drop regression")
	}
	if (site == "A" && landingHealth != 100) || (site == "B" && (landingHealth <= 0 || landingHealth >= 100)) {
		panic("fall scale regression")
	}
	if (site == "A" && (heavy || cooldown != 0)) || (site == "B" && (!heavy || cooldown != 5)) {
		panic("heavy armor purchase or cooldown regression")
	}
	if fired <= 0 || (site == "A" && (!rebought || tasers != 2)) || (site == "B" && (!recharged || tasers != 1)) {
		panic("Zeus life cycle regression")
	}
	if site == "A" && (explosion <= 0 || delay != rate*4 || burn <= 0) {
		panic("replicated effects regression")
	}
}
