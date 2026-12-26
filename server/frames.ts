import type { Battle, Unit } from '../src/sim.ts'
import type { Frame, Position, Terrain } from '../src/protocol.ts'

const round = (n: number) => Math.round(n * 1000) / 1000

function pose(u: Unit): Position {
  const result: Position = {
    x: round(u.x),
    z: round(u.z),
    yaw: round(u.yaw),
    gun: round(u.gun),
    hp: round(u.hp),
    speed: round(u.speed),
    reload: round(u.reload),
    traveled: round(u.traveled),
    mud: round(u.mud),
  }
  if (u.yawRate) result.yawRate = round(u.yawRate)
  if (u.warning) {
    result.warning = round(u.warning)
    result.targetSlot = u.targetSlot
  }
  if (!u.hp) {
    result.wreck = round(u.wreck)
    if (u.abandoned) result.abandoned = true
    if (u.cookoff) result.cookoff = true
    if (u.respawn) result.respawn = round(u.respawn)
    if (u.departed) result.departed = true
  }
  if (u.fired) result.fired = u.fired
  if (u.hits) result.hits = u.hits
  if (u.repair) result.repair = round(u.repair)
  if (u.trackSide) result.trackSide = u.trackSide
  if (u.squad) {
    const { members, pinned, crouch, spread } = u.squad
    result.squad = { members, pinned: round(pinned), crouch: round(crouch), spread: round(spread) }
  }
  const faults = Object.entries(u.faults).filter(([, v]) => v > 0)
  if (faults.length) result.faults = Object.fromEntries(faults.map(([k, v]) => [k, round(v)]))
  if (u.scars.length) result.scars = u.scars
  return result
}

export function frame(g: Battle): Frame {
  return {
    type: 'frame',
    elapsed: round(g.elapsed),
    status: g.status,
    kills: g.kills,
    crew: g.crew ? { ...g.crew, ammo: g.ammo } : undefined,
    allies: g.players.map(pose),
    enemies: g.enemies.map((e) => (e.spotted || e.hp === 0 ? pose(e) : null)),
    shots: g.shots.map(({ owner, ...s }) => ({
      ...s,
      owner: g.players.includes(owner) ? g.players.indexOf(owner) : -1 - g.enemies.indexOf(owner),
    })),
    smoke: g.smoke,
    effects: g.effects.map((e) => ({ ...e, prop: undefined })),
  }
}

// The initial forest is deterministic. Send only changes, and only after the
// terrain changes or when a client reconnects, never the entire forest per tick.
export function terrain(g: Battle): Terrain {
  const { items, initialCount } = g.props
  const broken: number[] = []
  for (let i = 0; i < initialCount; i++) if (items[i].broken) broken.push(i)
  return { type: 'terrain', broken, added: items.slice(initialCount), craters: g.craters }
}
