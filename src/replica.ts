import { Battle, type Unit, type Fault } from './sim.ts'
import { delta, dist, offset } from './data.ts'
import type { Frame, Position, Room, Terrain } from './protocol.ts'

// Preserve object identities for the renderer, sight markers and tap-to-fire.
// Only interpolate the presentation. Damage, aim checks and physics stay on the server.
export class Replica {
  game: Battle
  slot: number
  private latest = new Map<Unit, Position>()
  private age = 0
  private first = true
  get ready() {
    return !this.first
  }
  constructor(room: Room, id: number) {
    const [lead, ...wing] = room.members.map((m) => m.tank)
    this.game = new Battle(lead, room.winter, wing, room.crewView)
    this.slot = room.crewView ? 0 : room.members.findIndex((m) => m.id === id)
    this.game.player = this.game.players[this.slot]
    this.game.tactical = room.tactical
  }
  terrain(data: Terrain) {
    const g = this.game
    for (const i of data.broken) g.props.items[i].broken = true
    data.added.forEach((o, i) => {
      const current = g.props.items[g.props.initialCount + i]
      if (current) Object.assign(current, o)
      else {
        g.props.items.push(o)
        g.props.index(o)
      }
    })
    g.craters = data.craters
  }
  private received(u: Unit, next: Position | null, ally: boolean) {
    if (!next) {
      u.spotted = false
      u.warning = 0
      this.latest.delete(u)
      return
    }
    if (this.first || !this.latest.has(u) || !u.hp || !next.hp || dist(u, next) > 4) {
      u.x = next.x
      u.z = next.z
      u.gun = next.gun
      u.yaw = next.yaw
    }
    this.latest.set(u, next)
    u.hp = next.hp
    u.speed = next.speed
    u.yawRate = next.yawRate ?? 0
    u.reload = next.reload
    u.traveled = next.traveled
    u.mud = next.mud
    u.warning = next.targetSlot === this.slot ? (next.warning ?? 0) : 0
    u.spotted = next.hp > 0
    if (!ally && next.hp > 0) u.lastSeen = { x: next.x, z: next.z, time: this.game.elapsed }
    u.abandoned = !!next.abandoned
    u.cookoff = !!next.cookoff
    u.wreck = next.wreck ?? 0
    u.respawn = next.respawn ?? 0
    u.departed = !!next.departed
    u.fired = next.fired ?? 0
    u.hits = next.hits ?? 0
    u.repair = next.repair ?? 0
    u.trackSide = next.trackSide ?? 0
    if (u.squad && next.squad) Object.assign(u.squad, next.squad)
    for (const key of Object.keys(u.faults) as Fault[]) u.faults[key] = next.faults?.[key] ?? 0
    if (next.scars) {
      const last = u.scars.at(-1),
        received = next.scars.at(-1)!
      if (
        u.scars.length !== next.scars.length ||
        last?.yaw !== received.yaw ||
        last.lateral !== received.lateral
      )
        u.scars = next.scars
    } else if (u.scars.length) u.scars = []
  }
  frame(f: Frame) {
    const g = this.game
    this.age = 0
    g.elapsed = f.elapsed
    g.status = f.status
    g.kills = f.kills
    if (g.crew && f.crew) {
      g.crew.elevation = f.crew.elevation
      g.crew.mark = f.crew.mark
      g.ammo = f.crew.ammo
    }
    f.allies.forEach((p, i) => this.received(g.players[i], p, true))
    f.enemies.forEach((p, i) => this.received(g.enemies[i], p, false))
    g.shots = f.shots.map((s) => ({
      ...s,
      owner: s.owner >= 0 ? g.players[s.owner] : g.enemies[-1 - s.owner],
    }))
    g.smoke = f.smoke
    for (const e of f.effects) {
      const remote = e.slot !== undefined && e.slot !== this.slot
      if (remote && (e.type === 'hurt' || e.type === 'crew')) continue
      if (g.effects.length < 128) g.effects.push({ ...e, remote })
    }
    this.first = false
  }
  update(dt: number) {
    this.age = Math.min(0.075, this.age + dt)
    for (const [u, next] of this.latest) {
      const local = u === this.game.player
      const k = 1 - Math.exp(-dt * (local ? 37 : 22))
      const projected = offset(next, next.yaw, next.speed * this.age)
      u.x += (projected.x - u.x) * k
      u.z += (projected.z - u.z) * k
      u.yaw += delta(u.yaw, next.yaw) * k
      u.gun += delta(u.gun, next.gun) * k
      if (this.game.status === 'playing') {
        u.reload = Math.max(0, next.reload - this.age)
        if (u.warning) u.warning = Math.max(0, (next.warning ?? 0) - this.age)
      }
    }
  }
}
