# Six boss strategies

The planner has to answer two questions on every frame. Where will Isaac be safe after he finishes moving? Will a tear fired from that position actually reach anything? The relative importance of those questions changes during each fight.

All timing and geometry below refer to observations from Rebirth v1.05. The numbers are controller settings fitted to these encounters. See the [input format](controller.md) and [recorded results](../results/wins.csv).

## Mom's Heart

**Clear the eyes, then shoot across the room.** Early in the fight, an eye that is winding up a laser takes priority over a shot at the Heart. Once the eye locks its angle, the pilot marks a ray starting at the eye. Crossing behind its origin is safe. Walking along the ray is expensive even before it appears.

When the Heart rises, the pilot avoids the area directly below the guts and searches for another target. A collapsing Globin can still block Isaac's path. The pilot keeps it on the danger list even when it stops shooting at it.

The gaps in the spiral widen away from the center. During the barrage the pilot favors a horizontal firing lane far enough from the origin to slip between shots. It remembers which flank it chose so that small movements do not keep sending Isaac back across the room.

[Controller](../src/pilot.hpp) · [Eye, projectile and collision tests](../tests/test-pilot.cpp)

## Satan

**Change plans when the target changes.**

1. **The Fallen.** Project the four arms of the cross laser during the windup. If a wall closes off the short escape route, take the wider side early.
2. **The split.** Simulate both pursuers turning toward Isaac's future position. A straight retreat buys time but eventually runs out of room. The controller compares paths around the next corner while it can still turn.
3. **Satan's body.** The two hands spread projectiles outward. Use the inner lane to keep shooting and move laterally when a sweeping laser starts. The tests check both sides of the room.
4. **Stomps.** Start moving when the shadow appears. Predict where nearby explosive leeches will be at impact and keep those areas clear too. Once the foot lands, find a horizontal or vertical line of fire before the next shadow arrives.

The inactive statue can report zero HP before the fight even starts. The encounter tracker waits for the foot phase and an empty boss count before declaring a clear.

[Controller](../src/satan.hpp) · [Phase and escape tests](../tests/test-satan.cpp)

## Isaac

**Use the side walls during the opening spiral.** The fast spiral curves back toward the center near the two lateral walls. From there the pilot can line up horizontally with the boss and keep shooting. A nearby attacking baby can interrupt this priority.

Below roughly half health the pilot leaves more space around the boss. During the light sweep, the boss becomes untargetable. Each active light column becomes a local hazard. The pilot can move through an opening without wasting shots on the effects or the absent boss.

[Controller](../src/isaac.hpp) · [Target selection and light sweep tests](../tests/test-isaac.cpp)

## Blue Baby

**Distinguish the shield from the chase.** The orbiting flies have a health field. Following them pulls Isaac out of his firing lane. The controller ignores those flies when aiming and switches to a nearby chasing fly when it breaks away.

A homing shot bends differently depending on which way Isaac moves. The planner gives each candidate route its own copy of the nearby homing projectiles and advances them toward that route's predicted player position. This changes which gaps are safe.

When Blue Baby pins Isaac against the short wall, the controller commits to one escape direction until it gets past the boss. In the recorded win the boss died at 11:01.5. Ten enemies and four projectiles remained, so the controller continued until 11:14.3.

[Controller](../src/blue-baby.hpp) · [Shield, corner and homing tests](../tests/test-blue-baby.cpp)

## The Lamb

**Move with the gap.** The five spiral arms are spaced 72 degrees apart. From a projectile's heading and distance to the head, the pilot estimates the angle of the moving gap halfway between two arms. It scores positions against where that gap will be when Isaac arrives.

Explosive shots need more clearance. The controller sets aside space for the blast along the landing path. For curving shots, it approximates the next arc with three short straight segments and refits them on the next frame.

After the split, the pilot usually targets the vulnerable body first. During the cross-laser windup it moves into a diagonal opening. Once the beams appear, it tracks rotation modulo 90 degrees, so a different arm becoming visible does not look like a sudden turn.

[Controller](../src/lamb.hpp) · [Split, explosive volley and rotating cross tests](../tests/test-lamb.cpp)

## Mega Satan

**Keep an escape route open while aiming.** The head starts at 3,000 HP, each hand at 600. The skull is a separate 2,000 HP target. These are different entities with different attack timings.

| Recorded time | Threat | Decision |
| --- | --- | --- |
| 0:00 | Head and hands | Reserve space beside the beam and avoid the landing points of the fists. |
| 1:48 | Famine and Pestilence | Separate the shots that can be threaded from the lobs that explode on landing. |
| 2:59 | War and Death | Leave the horizontal charge lane and account for bombs pushing each other apart. |
| 3:38 | Masked Knights | Step out of the charge, turn behind a knight and follow it with tears. |
| 6:12 | Super Sins | Reassess targets after splits, leave turning room for fast pursuers and track fading trails. |
| 10:40–10:43 | Two hits | One heart remains for the rest of the fight. |
| 11:30 | Uriel | Build lateral speed before the aimed fan leaves the angel. |
| 12:34 | Gabriel | Anticipate the full beam through both sides of its origin. |
| 17:07 | Skull | Track each projectile's sideways movement and predict where the gaps will be. |
| 20:55 | Skull HP reaches zero | Wait for the collapse and the transition into the ending. |

### Dodging too early can still get Isaac hit

The giant laser appears about 72 display frames after the mouth opens. A path that clears the middle but runs into the stationary hand still fails. The pilot checks both obstacles. During alternating slams it also models when a fist lifts, so its last downward velocity does not turn into a permanent wall.

### Why the AI once stopped firing

In one attempt Pestilence reached exactly zero HP after 80 ordinary tears and kept attacking. A strict positive-HP target filter let the bot dodge forever. The Mega Satan controller now checks whether an enemy is still solid. A regression test covers both the zero-HP rider and the mount with a negative HP reading.

### Getting behind a Masked Knight

![A three-step flank against a rightward charge](knight.svg)

The pilot takes the knight's dominant velocity axis as its forward direction. The dot product of that direction with the vector from the knight to Isaac tells it which side Isaac is on. A negative value means Isaac is behind.

When approaching head-on, the planner creates a sideways gap. As the knight passes it closes the gap and aims for a position about 105 room units behind the knight. Once in the lane, it shoots in the knight's direction of travel. Try the [standalone example](../examples/knight.cpp) or reverse the charge direction in the [mirrored test](../tests/test-mega-satan.cpp).

### Surviving the skull

Some shots oscillate more than 30 room units sideways while their reported headings barely change. The pilot associates each projectile with a stable ID, keeps its last 12 lateral steps and fits a sine and cosine with a 30-tick period. It rejects weak or implausible fits. A straight shot then follows the simpler prediction.

The search scores up to 40 display frames ahead against those predicted positions. In the recorded fight the skull lost health 572 times. The last tear removed the remaining 1.5 HP. The ending started about 4.4 seconds later.

[Controller](../src/mega-satan.hpp) · [Beam, knight, pursuit and projectile tests](../tests/test-mega-satan.cpp)
