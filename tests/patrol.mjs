import { dist, mainRoad, southRoad, westRoad, eastRoad, northRoad } from '../src/data.ts'
import { TouchDrive } from '../src/drive.ts'
import { soft } from '../src/world.ts'
import { Battle } from '../src/sim.ts'

// Drive the roads with the same steering, speed limits and gun controls as a player.
export const path = [
  [0, 32],
  [mainRoad(19), 19],
  [6, 11],
  [-5, southRoad(-5)],
  [-18, southRoad(-18)],
  [-27, southRoad(-27)],
  [westRoad(-6), -6],
  [westRoad(-18), -18],
  [westRoad(-23), -23],
  [-14, northRoad(-14)],
  [-4, northRoad(-4)],
  [11, northRoad(11)],
  [25, northRoad(25)],
  [eastRoad(-23), -23],
  [eastRoad(-6), -6],
  [31, 9],
  [17, southRoad(17)],
  [mainRoad(9), 9],
  [mainRoad(-4), -4],
  [mainRoad(-20), -20],
  [mainRoad(-30), -30],
  [mainRoad(-40), -40],
].map(([x, z]) => ({ x, z }))
export const westLoop = [0, 1, 3, 4, 5, 6, 7, 8, 7, 6, 5, 4, 3, 2, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7].map(
  (i) => path[i]
)

// Follow the same road circuit with tap-to-drive, including around disabled
// vehicles. Prioritise guns preparing to fire and aim over low walls.
// No access to hidden positions or internal AI orders.
export function patrol(model, debug = false, winter = false, holdAtJunction = false) {
  const g = new Battle(model, winter),
    p = g.player
  const drive = new TouchDrive()
  // Scout the east road before the village. On dry ground the Stuart
  // has the speed to clear the western approach and double back first.
  const east = [0, 1, 2, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 17, 18, 19, 20, 21]
  const route =
    model === 'jumbo' ? path : model === 'stuart' && !winter ? westLoop : east.map((i) => path[i])
  let holdUntil = 0
  let next = 0,
    timeout = 12
  const rank = (u) =>
    dist(u, p) - (u.model === 'pak' ? 27 : u.model === 'squad' ? 12 : 0) - (u.warning ? 12 : 0)
  while (next < route.length * 3 && g.elapsed < 200 && p.hp && g.status !== 'victory') {
    const q = route[next % route.length]
    if (
      dist(q, p) < (model === 'stuart' && winter ? 3 : 3.5) ||
      g.elapsed > timeout ||
      (!drive.route.length && !drive.go(g, q))
    ) {
      next++
      // A cautious alternative is to pause under cover at the northwest
      // junction before crossing in front of the northern village.
      if (next === 9 && holdAtJunction) holdUntil = g.elapsed + 2
      drive.stop()
      timeout = g.elapsed + 13
      continue
    }
    const seen = g.enemies.filter((u) => u.hp && u.spotted).sort((a, b) => rank(a) - rank(b))
    const u = seen.find((u) => !g.cover(u, true)) ?? seen.find((u) => soft(g.cover(u)))
    g.ammo = u && (u.model === 'pak' || u.model === 'squad') ? 'HE' : 'AP'
    const control = {
      drive: g.elapsed < holdUntil ? undefined : drive.update(g, 1 / 60),
      throttle: 0,
      steer: 0,
      fire: !!u,
      target: u ?? q,
      high:
        !!u &&
        (g.cover(u)?.kind === 'wall' ||
          (u.model === 'panther' && model !== 'stuart') ||
          (model !== 'jumbo' && u.model === 'panzer')),
    }
    g.step(1 / 60, control)
    if (debug)
      for (const e of g.effects)
        if (['kill', 'hurt', 'bail', 'fire'].includes(e.type))
          console.log(g.elapsed.toFixed(1), e.type, e.enemy, e.label, Math.round(p.hp), next, u?.model)
    g.effects.length = 0
  }
  if (debug) console.log(model, g.status, g.elapsed, g.kills, g.fired, g.hits)
  return g
}
