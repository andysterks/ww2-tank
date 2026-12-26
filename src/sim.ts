import {
  angle,
  bridge,
  blast,
  height,
  road,
  wetness,
  bounds,
  clamp,
  delta,
  dist,
  offset,
  formation,
  reinforcements,
  randomizer,
  sight,
  spawn,
  specs,
  type Allied,
  type Ammo,
  type Model,
  type Point,
} from './data.ts'
import { obstruction, planManeuver, type Order } from './tactics.ts'
import { PropGrid, soft, type Prop } from './world.ts'
import { driveStep, trackStep, type DriveOrder } from './drive.ts'
import { intersection, visible, viewRange } from './visibility.ts'
import {
  bodyRadius,
  firedFrom,
  infantryStep,
  newSquad,
  soldierPosition,
  suppress,
  torsoHeight,
  traceSoldiers,
  training,
  type Squad,
} from './infantry.ts'
import {
  boreHeight,
  traceSight,
  traverse,
  depression,
  elevationLimit,
  type CrewState,
  type CrewView,
  type Aim,
} from './crew.ts'
import { faultTimes, repairDelay, repairHull } from './repairs.ts'
export type Fault = 'track' | 'engine' | 'fire' | 'ring' | 'gun' | 'optics'
export const faultNames = {
  track: 'Track off',
  engine: 'Engine damaged',
  fire: 'Engine fire',
  ring: 'Turret jam',
  gun: 'Gun jam',
  optics: 'Optics damaged',
}
export interface Scar {
  yaw: number
  high: boolean
  pierced: boolean
  lateral: number
}
export interface Smoke extends Point {
  life: number
  radius: number
}
export interface Crater extends Point {
  radius: number
}
export interface Unit extends Point {
  model: Model
  squad?: Squad
  yaw: number
  yawRate: number
  gun: number
  hp: number
  speed: number
  reload: number
  alert: number
  lastContact?: Point
  lost: number
  order?: Order
  maneuver?: { throttle: number; steer: number }
  flank: number
  nextDecision: number
  warning: number
  radius: number
  spotted: boolean
  wreck: number
  home: Point
  flash: number
  lastSeen?: Point & { time: number }
  faults: Record<Fault, number>
  trackSide: number
  scars: Scar[]
  retreat: number
  patrol: number
  abandoned: boolean
  mud: number
  traveled: number
  cookoff: boolean
  fired: number
  hits: number
  repair: number
  respawn: number
  departed: boolean
  targetSlot?: number
}
export interface Shot extends Point {
  yaw: number
  owner: Unit
  ammo: Ammo
  range: number
  traveled: number
  high: boolean
  y0: number
  slope: number
  direct?: boolean
}
export interface Input {
  ammo?: Ammo
  drive?: DriveOrder
  // Only the server assembles this for a shared Sherman.
  lay?: Aim
  hold?: boolean
  throttle: number
  steer: number
  fire: boolean
  target: Point
  high: boolean
}
export interface Effect extends Point {
  type:
    | 'fire'
    | 'impact'
    | 'blast'
    | 'kill'
    | 'crush'
    | 'float'
    | 'hurt'
    | 'fall'
    | 'ricochet'
    | 'collapse'
    | 'secondary'
    | 'crew'
    | 'bail'
    | 'radio'
    | 'armor'
    | 'splash'
  y?: number
  size?: number
  prop?: Prop
  call?: 'spotted' | 'hit' | 'brokenTrack' | 'jam' | 'burn' | 'fixed' | 'destroyed' | 'gun88'
  yaw?: number
  label?: string
  enemy?: boolean
  slot?: number
  remote?: boolean
}
export const unit = (model: Model, x: number, z: number, yaw: number): Unit => ({
  model,
  squad: model === 'squad' ? newSquad() : undefined,
  x,
  z,
  yaw,
  yawRate: 0,
  gun: yaw,
  hp: specs[model].hp,
  speed: 0,
  reload: 0,
  alert: 0,
  lost: 0,
  flank: model === 'luchs' || model === 'panther' ? -1 : 1,
  nextDecision: 0,
  warning: 0,
  radius: specs[model].width * 0.6,
  spotted: false,
  wreck: 0,
  home: { x, z },
  flash: 0,
  faults: { track: 0, engine: 0, fire: 0, ring: 0, gun: 0, optics: 0 },
  trackSide: 0,
  scars: [],
  retreat: 0,
  patrol: 1,
  abandoned: false,
  mud: 0,
  traveled: 0,
  cookoff: false,
  fired: 0,
  hits: 0,
  repair: 0,
  respawn: 0,
  departed: false,
})
export function armor(u: Unit, incoming: number, high = false) {
  const s = specs[u.model]
  const a = delta(high ? u.gun : u.yaw, incoming + Math.PI)
  const front = Math.cos(a),
    side = Math.abs(Math.sin(a))
  const face = side > Math.abs(front) ? 1 : front > 0 ? 0 : 2
  const slope = high ? (s.turretSlope?.[face] ?? 0) : s.slope[face]
  const effective =
    (high ? s.turret : s.hull)[face] / (Math.max(side, Math.abs(front)) * Math.cos((slope * Math.PI) / 180))
  return { face, effective, zone: (high ? 'Turret ' : '') + ['front', 'side', 'rear'][face] }
}
export class Battle {
  crew?: CrewState
  player: Unit
  players: Unit[]
  enemies = spawn.map(([model, x, z, a]) => unit(model, x, z, a))
  props = new PropGrid()
  ammo: Ammo = 'AP'
  shots: Shot[] = []
  effects: Effect[] = []
  status: 'ready' | 'playing' | 'victory' | 'defeat' = 'ready'
  elapsed = 0
  get repair() {
    return this.player.repair
  }
  get fired() {
    return this.player.fired
  }
  get hits() {
    return this.player.hits
  }
  get focus() {
    return this.player.hp ? this.player : (this.players.find((u) => u.hp) ?? this.player)
  }
  kills = 0
  random = randomizer(73)
  tactical = true
  winter: boolean
  smoke: Smoke[] = []
  craters: Crater[] = []
  terrainRevision = 0
  reserve = false
  private nextScan = 0
  private nextReport = 0
  private damageRoll = randomizer(183)
  private wrecks = new Map<Unit, Prop>()
  constructor(model: Allied = 'sherman', winter = false, team: Allied[] = [], view?: CrewView) {
    this.winter = winter
    if (view) {
      this.crew = { view, elevation: 0 }
      model = 'sherman'
      team = []
    }
    this.players = [model, ...team].map((m, i) => {
      const { x, z } = formation[i]
      return unit(m, x, z, 0)
    })
    this.player = this.players[0]
    this.enemies.push(...reinforcements.slice(0, 2 * team.length).map(([m, x, z, a]) => unit(m, x, z, a)))
    const experience = ['green', 'veteran', 'regular'] as const
    let squadIndex = 0
    for (const u of this.enemies)
      if (u.squad) u.squad.experience = experience[squadIndex++ % experience.length]
    this.scan()
  }
  scan() {
    for (const u of this.enemies) {
      if (u.hp <= 0) continue
      const seen = this.players.some((p) => p.hp > 0 && visible(this, p, u, viewRange(p)))
      if (seen) {
        if (
          !u.spotted &&
          this.status === 'playing' &&
          (!u.lastSeen || this.elapsed - u.lastSeen.time > 4) &&
          this.elapsed >= this.nextReport
        ) {
          this.events(u, 'crew', { call: u.model === 'pak' ? 'gun88' : 'spotted' })
          this.nextReport = this.elapsed + 3
        }
        u.lastSeen = { x: u.x, z: u.z, time: this.elapsed }
      }
      u.spotted = seen
    }
  }
  private events(at: Point, type: Effect['type'], extra: Partial<Effect> = {}) {
    const slot = this.players.indexOf(at as Unit)
    this.effects.push({ type, x: at.x, z: at.z, slot: slot >= 0 ? slot : undefined, ...extra })
  }
  private breakProp(o: Prop, yaw: number, he = false) {
    if (o.broken) return
    if (soft(o)) {
      this.terrainRevision++
      o.broken = true
      if (o.kind === 'pine' || o.kind === 'oak') {
        o.fallen = yaw
        this.events(o, 'fall', { prop: o, yaw, size: o.scale })
      } else this.events(o, 'crush')
    } else if (o.kind === 'cabin' || o.kind === 'wall' || o.kind === 'truck') {
      o.hits = (o.hits ?? 0) + (he ? 2 : 1)
      if (o.hits >= (o.kind === 'cabin' ? 3 : 2)) {
        this.terrainRevision++
        o.broken = true
        if (o.kind === 'cabin') {
          // Solid gable and foundation remain as cover after the roof falls.
          const remains: Prop = { ...o, kind: 'ruin', variant: 0, broken: false, radius: 3.05 }
          this.props.items.push(remains)
          this.props.index(remains)
        }
        this.events(o, 'collapse', { prop: o, yaw })
        this.cloud(o, 3.7, 3.2)
      }
    }
    if (o.broken && o.kind !== 'post')
      for (const e of this.enemies)
        if (e.squad && e.hp && dist(o, e) < o.radius + 2.25) suppress(e, o, 0.85, true)
  }
  private cloud(at: Point, life: number, radius: number) {
    this.smoke.push({ x: at.x, z: at.z, life, radius })
  }
  traction(u: Unit) {
    const f = u.faults
    if (f.track) return 0
    const ahead = offset(u, u.yaw, u.speed < 0 ? -2 : 2)
    const rise = (height(ahead.x, ahead.z) - height(u.x, u.z)) * 0.5
    const wet = wetness(u.x, u.z),
      woods = clamp((road(u.x, u.z) - 3) / 4)
    const drag = !u.squad
      ? this.winter
        ? 0.09 + woods * 0.41 + wet * 0.24
        : wet * 0.4 + woods * 0.32
      : this.winter
        ? 0.06 + woods * 0.22 + wet * 0.1
        : wet * 0.33 + woods * 0.11
    const crater = this.craters.some((c) => dist(c, u) < c.radius)
    return (
      clamp(1 - drag - clamp(rise * 0.88, 0, 0.4) - (crater ? 0.16 : 0), 0.4, 1) *
      (f.fire ? 0.42 : f.engine ? 0.56 : 1)
    )
  }
  cover(target: Point, high = false) {
    return obstruction(this, this.player, target, high)
  }
  blastReaches(target: Point, cover = this.cover(target)) {
    if (!cover) return true
    const yaw = angle(this.player, target)
    const impact = intersection(this.player, cover, cover.radius, Math.sin(yaw), Math.cos(yaw))
    return dist(this.player, target) - impact <= blast.lethal
  }
  move(u: Unit, step: number) {
    if (!step) return
    const p = offset(u, u.yaw, step),
      r = u.radius * 0.78
    for (const o of this.props.near(p)) {
      if (o.broken) continue
      const d = dist(o, p),
        hit = r + o.radius
      if (d >= hit) continue
      const tree = o.kind === 'pine' || o.kind === 'oak'
      const threshold = u.model === 'jumbo' ? 1.12 : u.model === 'stuart' ? 0.76 : 0.94
      if (
        u.model !== 'squad' &&
        (o.kind === 'bush' ||
          o.kind === 'post' ||
          (tree && o.scale < threshold && Math.abs(u.speed) > (u.model === 'jumbo' ? 2.4 : 3.25)))
      ) {
        this.breakProp(o, u.yaw + (step < 0 ? Math.PI : 0))
        if (tree) u.speed *= 0.68
      } else {
        const f = (hit - d) / Math.max(0.001, d)
        p.x += (p.x - o.x) * f
        p.z += (p.z - o.z) * f
      }
    }
    for (const v of [...this.players, ...this.enemies]) {
      if (v === u || v.hp <= 0) continue
      const d = dist(p, v),
        gap = u.radius + v.radius
      if (d < gap) {
        const f = (gap - d) / Math.max(0.001, d)
        p.x += (p.x - v.x) * f
        p.z += (p.z - v.z) * f
      }
    }
    const x = clamp(p.x, -bounds, bounds),
      z = clamp(p.z, -bounds, bounds)
    const travel = Math.hypot(x - u.x, z - u.z)
    // Keep some drive on a glancing contact so the tracks can pull the hull
    // around a wreck. A direct impact or the map edge still stops the tank.
    if (travel < Math.abs(step) * 0.007) u.speed = 0
    else if (travel < Math.abs(step) * 0.17) u.speed = clamp(u.speed, -2, 2)
    u.traveled += travel
    if (travel > 0.001) {
      const mud = wetness(x, z)
      u.mud = clamp(u.mud + travel * (mud * 0.095 + (road(x, z) > 3 ? 0.011 : 0.002)))
      if (mud > 0.55 && Math.floor(u.traveled * 1.75) !== Math.floor((u.traveled - travel) * 1.75))
        this.events({ x, z }, 'splash', { yaw: u.yaw })
    }
    u.x = x
    u.z = z
  }
  shoot(u: Unit, ammo: Ammo, range: number, high = false, aim?: Point) {
    const s = specs[u.model],
      enemy = !this.players.includes(u)
    const direct = !enemy && this.crew?.view === 'first'
    const y0 = height(u.x, u.z) + (direct ? boreHeight : u.model === 'squad' ? 1.33 : 1.78)
    const q = aim ?? (enemy ? this.player : offset(u, u.gun, range))
    const squad = !enemy && !high && ammo === 'AP' && this.infantryAt(q)
    const aimHeight = high ? 2.25 : squad ? torsoHeight(squad) : 1.41
    const slope = direct
      ? Math.tan(this.crew!.elevation)
      : (height(q.x, q.z) + aimHeight - y0) / Math.max(2, dist(q, u))
    this.shots.push({
      owner: u,
      ammo,
      x: u.x,
      z: u.z,
      yaw: u.gun,
      range,
      traveled: 0,
      high,
      y0,
      slope,
      direct: direct || undefined,
    })
    u.flash = u.squad ? 1.48 : 2.65
    this.nextScan = 0
    u.reload = s.reload * (enemy && !this.tactical ? 1.46 : 1)
    if (enemy) {
      u.order = undefined
      u.nextDecision = 0
      if (u.squad) firedFrom(u)
    }
    if (!enemy) u.fired++
    const light = u.model === 'stuart' || u.model === 'luchs'
    const support = u.model === 'pak' || u.model === 'squad'
    const barrel =
      u.model === 'pak' ? 5.41 : u.model === 'squad' ? 1.19 : light ? 2.15 : enemy ? 4.71 : 3.31
    const pivot = support ? u : offset(u, u.yaw, s.length * 0.068)
    const gunner = u.squad ? soldierPosition(u, u.squad.members & 1 ? 0 : 1) : pivot
    const muzzle = offset(gunner, u.gun, barrel)
    const y = height(u.x, u.z) + (support ? 1.45 : light ? 1.99 : 2.34)
    this.effects.push({
      type: 'fire',
      yaw: u.gun,
      enemy,
      ...muzzle,
      y: direct ? y0 + slope * barrel : y,
      slot: enemy ? undefined : this.players.indexOf(u),
    })
  }
  private infantryAt(target: Point) {
    return this.enemies.find((u) => u.squad && u.hp && u.spotted && dist(target, u) < 1.5)?.squad
  }
  private disable(u: Unit, shot: Shot, face: number, lateral: number, he: boolean) {
    const player = this.players.includes(u),
      roll = this.damageRoll()
    let fault: Fault
    // Hit location narrows the possible failures. The crew clears each fault automatically.
    if (shot.high && !he) fault = face === 0 && roll < 0.58 ? 'gun' : roll < 0.81 ? 'ring' : 'optics'
    else if (he || Math.abs(lateral) > 0.62) fault = 'track'
    else if (face === 2) fault = roll < 0.36 ? 'fire' : 'engine'
    else if (face === 1) fault = roll < 0.52 ? 'track' : 'engine'
    else fault = roll < 0.46 ? 'optics' : 'track'
    const time = faultTimes[fault]
    u.faults[fault] = Math.max(u.faults[fault], time)
    if (fault === 'track') {
      u.speed = 0
      u.trackSide = (shot.x - u.x) * Math.cos(u.yaw) + (shot.z - u.z) * Math.sin(u.yaw) < 0 ? -1 : 1
    }
    if (fault === 'gun' || fault === 'ring') u.warning = 0
    if (player)
      this.events(u, 'crew', {
        call:
          fault === 'track' ? 'brokenTrack' : fault === 'gun' ? 'jam' : fault === 'fire' ? 'burn' : 'hit',
      })
    return faultNames[fault]
  }
  private knockout(u: Unit, bail = false) {
    u.hp = u.speed = u.warning = 0
    const enemy = !this.players.includes(u)
    u.abandoned = bail
    const vehicle = u.model !== 'squad'
    if (vehicle) {
      const wreck: Prop = {
        x: u.x,
        z: u.z,
        kind: 'wreck',
        radius: u.radius * 0.83,
        yaw: u.yaw,
        variant: 0,
        broken: false,
        scale: 1,
      }
      this.props.items.push(wreck)
      this.terrainRevision++
      this.props.index(wreck)
      if (!enemy) this.wrecks.set(u, wreck)
      if (!bail) this.cloud(u, 7, 2.45)
    }
    if (bail) this.events(u, 'bail', { yaw: u.yaw, label: 'Crew bailed out', enemy })
    else
      this.events(u, 'kill', {
        enemy,
        label: specs[u.model].name,
        size: vehicle ? (u.cookoff ? 1.42 : 1) : 0.53,
      })
    if (enemy) {
      for (const ally of this.enemies)
        if (ally.squad && ally.hp && dist(ally, u) < 10.5)
          suppress(ally, u, 1.1, !!u.squad || ally.squad.experience !== 'veteran')
      this.kills++
      if (this.kills === this.enemies.length) this.status = 'victory'
    } else if (this.players.every((p) => p.hp <= 0)) this.status = 'defeat'
    else u.respawn = 12
  }
  withdraw(slot: number) {
    const p = this.players[slot]
    p.hp = p.speed = p.respawn = 0
    p.departed = true
    const wreck = this.wrecks.get(p)
    if (wreck) {
      wreck.broken = true
      this.terrainRevision++
    }
    if (this.status === 'playing' && this.players.every((t) => t.hp <= 0)) this.status = 'defeat'
  }
  private reinforce(p: Unit, dt: number) {
    if (p.departed) return
    p.wreck += dt
    p.respawn = Math.max(0, p.respawn - dt)
    if (p.respawn) return
    const entry = [p.home, ...formation, { x: 0, z: 56 }].find(
      (q) =>
        [...this.players, ...this.enemies].every((t) => !t.hp || dist(t, q) > p.radius + t.radius + 0.4) &&
        this.props.near(q).every((o) => o.broken || dist(o, q) > p.radius * 0.78 + o.radius)
    )
    if (!entry) {
      p.respawn = 1
      return
    }
    const wreck = this.wrecks.get(p)
    if (wreck) {
      wreck.broken = true
      this.terrainRevision++
    }
    this.wrecks.delete(p)
    Object.assign(p, unit(p.model, entry.x, entry.z, 0), { fired: p.fired, hits: p.hits, home: p.home })
    this.events(p, 'radio', { label: 'Reinforcements on the southern road' })
  }
  private hitSquad(u: Unit, shot: Shot, attenuation: number, member?: number) {
    const s = u.squad!
    const he = shot.ammo === 'HE'
    if (he && (attenuation === 1 || dist(u, shot) <= blast.lethal)) s.members = 0
    else {
      const candidates = [0, 1].filter((i) => s.members & (1 << i))
      const distance = (i: number) => dist(shot, soldierPosition(u, i))
      const index = member ?? candidates.sort((a, b) => distance(a) - distance(b))[0]
      if (!(s.members & (1 << index)) || (!he && member === undefined && distance(index) > bodyRadius))
        return
      s.members &= ~(1 << index)
    }
    if (!s.members) return this.knockout(u)
    u.hp = specs.squad.hp / 2
    suppress(u, shot, 2.15, true)
    if (u.spotted) this.events(u, 'float', { enemy: true, label: 'One soldier left' })
  }
  damage(u: Unit, shot: Shot, attenuation = 1, member?: number) {
    if (!u.hp) return
    if (u.squad) return this.hitSquad(u, shot, attenuation, member)
    const outgoing = this.players.includes(shot.owner),
      s = specs[shot.owner.model]
    const hit = armor(u, shot.yaw, shot.high)
    const softTarget = u.model === 'pak'
    const he = shot.ammo === 'HE'
    const pen = s.pen * (1 - shot.traveled * 0.0023)
    const pierced = softTarget || (!he && pen >= hit.effective)
    let damage = pierced ? s.power : outgoing ? Math.round(s.power * 0.21) : 0
    if (he) damage = softTarget ? 100 : Math.max(5, 27 - hit.effective * 0.19)
    if (outgoing && pierced && hit.face === 2 && !he && !softTarget) damage *= 1.28
    damage = Math.round(damage * attenuation)
    const lateral = clamp(
      ((shot.x - u.x) * Math.cos(shot.yaw) + (shot.z - u.z) * Math.sin(shot.yaw)) / u.radius,
      -1,
      1
    )
    if (!softTarget && attenuation === 1) {
      const a = shot.high ? u.gun : u.yaw
      u.scars.push({ yaw: delta(a, shot.yaw + Math.PI), high: shot.high, pierced, lateral })
      if (u.scars.length > 12) u.scars.shift()
      if (!he) {
        const normal = a + Math.round(delta(a, shot.yaw + Math.PI) / (Math.PI * 0.5)) * Math.PI * 0.5
        this.events(shot, pierced ? 'armor' : 'ricochet', {
          yaw: 2 * normal - shot.yaw + Math.PI,
          enemy: !outgoing,
        })
      }
      // A low penetrating shot into the side or rear can ignite stowed rounds.
      if (
        !he &&
        pierced &&
        !shot.high &&
        hit.face > 0 &&
        Math.abs(lateral) < 0.52 &&
        (outgoing || u.hp < specs[u.model].hp * 0.3) &&
        this.damageRoll() < 0.2
      ) {
        damage = u.hp
        u.cookoff = true
      }
    }
    u.hp = Math.max(0, u.hp - damage)
    if (!outgoing && damage > 0) {
      u.repair = repairDelay
      this.events(u, 'hurt', { yaw: shot.yaw })
    }
    if (!u.hp) {
      this.knockout(u)
      return
    }
    let label =
      damage === 0
        ? 'Deflected'
        : !pierced && !he
          ? 'Ricochet  −' + damage
          : (he ? 'HE' : hit.zone) + '  −' + damage
    if (!softTarget && damage > 0 && (pierced || (he && attenuation > 0.55))) {
      const part = this.disable(u, shot, hit.face, lateral, he)
      label = part + '  −' + damage
      if (outgoing) {
        u.retreat = 3.8
        u.order = undefined
        u.nextDecision = 0
      }
    } else if (!outgoing && damage > 0) this.events(u, 'crew', { call: 'hit' })
    this.events(u, 'float', { enemy: outgoing, label })
  }
  advance(shot: Shot, dt: number) {
    const enemy = !this.players.includes(shot.owner),
      speed = enemy ? (shot.owner.model === 'squad' ? 21 : 43) : 67
    const sin = Math.sin(shot.yaw),
      cos = Math.cos(shot.yaw)
    const travel = Math.min(dt * speed, shot.range - shot.traveled)
    let nearest = travel,
      obstacle: Prop | undefined,
      target: Unit | undefined,
      member: number | undefined
    let terrainHit = false
    if (shot.direct) {
      const hit = traceSight(this, shot, travel)
      nearest = hit.distance
      target = hit.target
      obstacle = hit.obstacle
      member = hit.member
      shot.high = !!hit.high
      terrainHit = !!hit.ground
    } else {
      for (const o of this.props.near(shot, travel + 4)) {
        if (o.broken || (o.kind === 'wall' && shot.high)) continue
        const d = intersection(shot, o, o.radius, sin, cos)
        if (d <= nearest) {
          nearest = d
          obstacle = o
        }
      }
      for (const u of enemy ? this.players : this.enemies) {
        if (u.hp <= 0) continue
        const precise = u.squad && shot.ammo === 'AP'
        const body = precise ? traceSoldiers(u, shot, sin, cos, nearest) : undefined
        const d = precise ? (body?.distance ?? Infinity) : intersection(shot, u, u.radius, sin, cos)
        if (d < nearest) {
          nearest = d
          target = u
          member = body?.member
          obstacle = undefined
        }
      }
    }
    const ground =
      terrainHit ||
      height(shot.x + nearest * sin, shot.z - nearest * cos) >=
        shot.y0 + (shot.traveled + nearest) * shot.slope
    shot.x += nearest * sin
    shot.z -= nearest * cos
    shot.traveled += nearest
    if (!ground && !obstacle && !target && shot.traveled < shot.range - 0.001) return true
    if (shot.direct && !ground && !obstacle && !target) return false
    const he = shot.ammo === 'HE'
    this.effects.push({ x: shot.x, z: shot.z, type: he ? 'blast' : 'impact', enemy })
    if (obstacle) this.breakProp(obstacle, shot.yaw, he)
    if (he || (!enemy && !obstacle && !target)) {
      if (!bridge(shot.x, shot.z) && !this.craters.some((c) => dist(shot, c) < 0.75)) {
        this.craters.push({ x: shot.x, z: shot.z, radius: he ? 2.18 : 1.12 })
        this.terrainRevision++
      }
      if (he) this.cloud(shot, 2.6, 2.18)
    }
    let hit = !!target
    if (target) {
      this.damage(target, shot, 1, member)
    }
    if (he) {
      for (const u of this.enemies) {
        if (u.hp <= 0 || u === target) continue
        const d = dist(shot, u)
        if (u.squad && d < blast.suppression) {
          suppress(u, shot, 1.25 + (blast.suppression - d) * 0.27, d < 6.4)
          // The blast flushes the team even if the gunner never spotted them.
          u.squad.flushed = 2.2
          this.nextScan = 0
        }
        if (d < blast.injury) {
          this.damage(u, shot, clamp(1 - d / 6.8))
          hit = true
        }
      }
      for (const o of this.props.near(shot)) {
        if (o !== obstacle && !o.broken && dist(o, shot) < (soft(o) ? blast.foliage : blast.structures))
          this.breakProp(o, shot.yaw, true)
      }
    }
    if (hit && !enemy) shot.owner.hits++
    return false
  }
  private recover(u: Unit, dt: number) {
    u.flash = Math.max(0, u.flash - dt)
    u.reload = Math.max(0, u.reload - dt)
    for (const k of Object.keys(u.faults) as Fault[]) {
      if (u.faults[k] <= 0) continue
      u.faults[k] = Math.max(0, u.faults[k] - dt)
      if (k === 'track' && !u.faults[k]) {
        u.trackSide = 0
        if (this.players.includes(u)) this.events(u, 'crew', { call: 'fixed' })
      }
    }
    if (u.faults.fire) u.hp = Math.max(1, u.hp - dt * 2)
  }
  private maneuver(u: Unit, goal: Point, reverse = false, pace = 1) {
    if (u.faults.track || dist(u, goal) < 0.5) return
    const turn = delta(u.yaw, angle(u, goal) + (reverse ? Math.PI : 0))
    u.maneuver = {
      steer: clamp((turn - u.yawRate * 0.11) / 0.21, -1, 1),
      throttle: pace * (reverse ? -1 : 1) * clamp((Math.cos(turn) - 0.42) * 2.05),
    }
  }
  private patrol(u: Unit, dt: number) {
    if (this.elapsed < 2.7) return
    if (u.model === 'tiger') {
      if (!this.reserve) return
      const q = u.z < -37.6 ? { x: -1.1, z: -36.7 } : { x: -5.1, z: -31.8 }
      this.maneuver(u, q, false, 0.76)
    } else {
      const q = offset(
        u.home,
        u.model === 'panzer' ? 1.66 : u.model === 'luchs' ? 0.06 : -0.02,
        u.patrol * 4.3
      )
      if (dist(u, q) < 0.8) u.patrol *= -1
      this.maneuver(u, q, Math.abs(delta(u.yaw, angle(u, q))) > Math.PI / 2, 0.48)
    }
    u.gun += clamp(delta(u.gun, u.yaw), -dt * 0.4, dt * 0.4)
  }
  private followOrder(u: Unit) {
    if (!u.lastContact || u.faults.track) return
    let order = u.order
    if (order && (this.elapsed >= order.until || dist(u, order.destination) < 0.72))
      u.order = order = undefined
    if (!order && this.elapsed >= u.nextDecision) {
      u.order = order = planManeuver(this, u, u.lastContact)
      u.nextDecision = this.elapsed + 0.51
    }
    if (order) this.maneuver(u, order.destination, order.reverse, this.tactical ? 1 : 0.6)
  }
  ai(u: Unit, dt: number) {
    u.maneuver = undefined
    this.decide(u, dt)
    if (!u.hp || u.squad || u.model === 'pak') return
    const m = u.maneuver as Unit['maneuver']
    trackStep(u, m?.throttle ?? 0, m?.steer ?? 0, dt, this.traction(u))
    this.move(u, u.speed * dt)
  }
  private decide(u: Unit, dt: number) {
    const s = specs[u.model]
    this.recover(u, dt)
    if (u.squad) u.speed = 0
    const mobile = u.model !== 'pak' && u.model !== 'squad'
    if (
      mobile &&
      u.hp < s.hp * 0.27 &&
      (u.faults.track || u.faults.fire || u.faults.engine) &&
      u.retreat < 2.94
    ) {
      this.knockout(u, true)
      return
    }
    u.retreat = Math.max(0, u.retreat - dt)
    if (
      u.model === 'tiger' &&
      !this.reserve &&
      (this.kills >= 3 || this.players.some((p) => p.hp && dist(u, p) < 34))
    ) {
      this.reserve = true
      this.events(u, 'radio', { label: 'Tiger leaving the northern village' })
    }
    const range = (u.model === 'squad' ? 19 : u.model === 'pak' ? 33 : 31) * (u.faults.optics ? 0.65 : 1)
    const detection = Math.min(viewRange(u), range + 4)
    // A gun committed to a shot keeps its target until it loses sight of it.
    // Outside the warning window prefer a nearer contact, with some hysteresis.
    let p: Unit | undefined
    let best = Infinity
    if (u.spotted || u.squad)
      for (const [i, candidate] of this.players.entries()) {
        if (!candidate.hp || !visible(this, u, candidate, detection)) continue
        const priority = dist(u, candidate) - (i === u.targetSlot ? (u.warning ? 100 : 3) : 0)
        if (priority < best) {
          best = priority
          p = candidate
        }
      }
    if (u.squad && !infantryStep(this, u, p, dt)) return
    if (!p) {
      u.warning = 0
      u.lost += dt
      if (mobile && u.lastContact && u.lost < 4.2 && this.tactical) {
        this.followOrder(u)
        return
      }
      u.alert = 0
      u.lastContact = u.order = undefined
      if (mobile) this.patrol(u, dt)
      return
    }
    const slot = this.players.indexOf(p)
    if (u.targetSlot !== undefined && slot !== u.targetSlot) {
      u.warning = u.alert = 0
      u.order = undefined
      u.nextDecision = 0
    }
    u.targetSlot = slot
    const d = dist(u, p)
    u.lost = 0
    u.lastContact = { x: p.x, z: p.z }
    u.alert += dt
    const a = angle(u, p),
      turn = (u.faults.ring ? 0.11 : u.squad ? s.turn : u.model === 'tiger' ? 0.82 : 1.15) * dt
    const warning = this.tactical
      ? u.model === 'pak'
        ? 1.65
        : u.model === 'squad'
          ? 1.18
          : 1.06
      : u.model === 'pak'
        ? 2.6
        : 2
    if (u.warning > 0 && !u.faults.gun) {
      // Track briefly during the warning, then visibly commit to a direction.
      if (u.warning > (this.tactical ? 0.68 : 1.55)) {
        const lead = this.tactical ? clamp(d / 43, 0.1, 0.52) * 0.65 : 0
        const predicted = offset(p, p.yaw, p.speed * lead)
        u.gun += clamp(delta(u.gun, angle(u, predicted)), -turn, turn)
      }
      u.warning = Math.max(0, u.warning - dt)
      if (!u.warning && u.reload <= dt) {
        if (u.squad && obstruction(this, u, p)) return
        const spread = u.squad ? training[u.squad.experience].error : 0.092
        const error = (this.random() - 0.5) * spread * (this.tactical ? 1 : 2.06)
        const aim = u.gun
        u.gun += error
        this.shoot(u, 'AP', sight + 4, this.random() < 0.25, p)
        u.gun = aim
      }
      return
    }
    u.gun += clamp(delta(u.gun, a), -turn, turn)
    const reaction = this.tactical
      ? u.model === 'pak'
        ? 2.59
        : u.squad
          ? training[u.squad.experience].reaction
          : 1.32
      : 3.5
    if (u.alert < 0.38) return
    const lane = obstruction(this, u, p)
    const blocked = !!lane && !soft(lane)
    const cooling = u.reload > warning + dt
    if (
      !u.faults.gun &&
      !blocked &&
      d <= range &&
      !cooling &&
      Math.abs(delta(u.gun, a)) < 0.08 &&
      u.alert >= reaction
    ) {
      u.warning = warning
      return
    }
    if (mobile && (this.tactical || u.retreat || cooling || blocked || d > range)) this.followOrder(u)
  }
  private control(p: Unit, dt: number, input: Input) {
    const grip = this.traction(p)
    const before = p.yaw
    if (input.drive) driveStep(p, input.drive, dt, grip)
    else trackStep(p, input.throttle, input.steer, dt, grip)
    this.move(p, p.speed * dt)
    if (this.crew) {
      p.gun += p.yaw - before
      this.ammo = input.ammo ?? this.ammo
      if (input.hold) return
      if (this.crew.view === 'first') {
        if (!input.lay) return
        const limit = dt * traverse * (p.faults.ring ? 0.18 : 1)
        p.gun += clamp(delta(p.gun, p.yaw + input.lay.bearing), -limit, limit)
        const lift = clamp(input.lay.elevation, depression, elevationLimit)
        this.crew.elevation += clamp(lift - this.crew.elevation, -dt * 0.25, dt * 0.25)
        // The gun fires along its current bore, never at the requested
        // bearing if the turret is still catching up.
        if (input.fire && !p.faults.gun && !p.reload) this.shoot(p, this.ammo, sight)
        return
      }
    }
    const aim = angle(p, input.target),
      turn = dt * (this.crew ? traverse * (p.faults.ring ? 0.18 : 1) : p.faults.ring ? 0.54 : 3.25)
    p.gun += clamp(delta(p.gun, aim), -turn, turn)
    if (input.fire && !p.faults.gun && p.reload <= 0) {
      const ammo = input.ammo ?? this.ammo
      const tolerance = ammo === 'AP' && this.infantryAt(input.target) ? 0.003 : 0.055
      if (Math.abs(delta(p.gun, aim)) >= tolerance) return
      this.shoot(
        p,
        ammo,
        ammo === 'HE' ? clamp(dist(p, input.target), 1, sight) : sight + 0.1,
        input.high,
        input.target
      )
    }
  }
  step(dt: number, input: Input) {
    this.stepTeam(dt, [input])
  }
  stepTeam(dt: number, inputs: (Input | undefined)[]) {
    if (this.status === 'victory' || this.status === 'defeat') return
    if (
      this.status === 'ready' &&
      inputs.some((i) => i && (i.throttle || i.steer || i.fire || i.drive?.strength))
    )
      this.status = 'playing'
    if (this.crew?.mark && (this.crew.mark.life -= dt) <= 0) this.crew.mark = undefined
    const active = this.status === 'playing'
    if (active) {
      this.elapsed += dt
      for (const f of this.smoke) {
        f.life -= dt
        f.x += dt * 0.19
      }
      this.smoke = this.smoke.filter((f) => f.life > 0)
    }
    for (const [slot, p] of this.players.entries()) {
      if (!p.hp) {
        if (active) this.reinforce(p, dt)
        continue
      }
      if (active) this.recover(p, dt)
      const yaw = p.yaw,
        shots = p.fired
      const input = inputs[slot]
      if (input) this.control(p, dt, input)
      else p.speed = p.yawRate = 0
      if (active) repairHull(p, dt, Math.abs(p.speed) > 0.01 || yaw !== p.yaw, p.fired !== shots)
    }
    if (!active) return
    if (this.elapsed >= this.nextScan) {
      this.scan()
      this.nextScan = this.elapsed + 0.066
    }
    for (const u of this.enemies) {
      if (u.hp > 0) this.ai(u, dt)
      else {
        u.wreck += dt
        const delay = u.cookoff ? 0.68 : 2.15
        if (!u.abandoned && u.model !== 'squad' && u.wreck >= delay && u.wreck - dt < delay) {
          this.events(u, 'secondary', { size: u.cookoff ? 1.42 : 0.74 })
          this.cloud(u, 3.2, 2.22)
        }
      }
    }
    this.shots = this.shots.filter((shot) => this.status === 'playing' && this.advance(shot, dt))
  }
}
