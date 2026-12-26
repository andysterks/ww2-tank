import { randomBytes, randomInt } from 'node:crypto'
import { roster, type Allied } from '../src/data.ts'
import { designate, stations, type CrewView, type Designation, type Station } from '../src/crew.ts'
import { Battle, type Input } from '../src/sim.ts'
import {
  callSigns,
  codeAlphabet,
  validCode,
  maxPlayers,
  type Member,
  type Message,
  type Room,
} from '../src/protocol.ts'
import { frame, terrain } from './frames.ts'

export interface Peer {
  send: (data: string) => void
  close: () => void
  seat?: Seat
}
interface Seat {
  info: Member
  peer?: Peer
  secret: string
  away: number
  input?: Input
  received: number
  lastMark?: number
  room: Match
}
interface Match {
  code: string
  host: number
  seats: Seat[]
  crewView?: CrewView
  swap?: Room['swap']
  swapUntil?: number
  winter: boolean
  tactical: boolean
  round: number
  battle?: Battle
  revision: number
  lastActivity: number
  startTime: number
  ended: boolean
}

const token = () => randomBytes(24).toString('base64url')
const isTank = (tank: unknown): tank is Allied => roster.includes(tank as Allied)
const isNumber = (v: unknown, maximum: number) =>
  typeof v === 'number' && Number.isFinite(v) && Math.abs(v) <= maximum
const send = (peer: Peer, message: Message) => peer.send(JSON.stringify(message))
const reject = (peer: Peer, message: string, fatal = false) => send(peer, { type: 'error', message, fatal })
const online = (s: Seat) => !!s.peer
const reconnectFor = 45_000
const expired = 15 * 60_000
const lifetime = 60 * 60_000

// Copy an allowlist of real controls. Clients cannot set world positions,
// team membership, aim accuracy, hit points, cooldowns or the simulation clock.
export function controls(data: unknown): Input | undefined {
  if (!data || typeof data !== 'object') return
  const i = data as Input
  if (
    !isNumber(i.throttle, 1) ||
    !isNumber(i.steer, 1) ||
    !isNumber(i.target?.x, 250) ||
    !isNumber(i.target?.z, 250) ||
    typeof i.fire !== 'boolean' ||
    typeof i.high !== 'boolean' ||
    (i.ammo !== 'AP' && i.ammo !== 'HE')
  )
    return
  const safe: Input = {
    throttle: i.throttle,
    steer: i.steer,
    fire: i.fire,
    high: i.high,
    ammo: i.ammo,
    target: { x: i.target.x, z: i.target.z },
  }
  if (i.drive !== undefined) {
    const d = i.drive
    if (
      !d ||
      !isNumber(d.heading, 10) ||
      !isNumber(d.strength, 1) ||
      d.strength < 0 ||
      typeof d.reverse !== 'boolean' ||
      typeof d.precision !== 'boolean'
    )
      return
    safe.drive = { heading: d.heading, strength: d.strength, reverse: d.reverse, precision: d.precision }
  }
  return safe
}

function tell(room: Match, message: Message) {
  const data = JSON.stringify(message)
  for (const seat of room.seats) seat.peer?.send(data)
}
function rosterUpdate(room: Match) {
  const snapshot: Room = {
    code: room.code,
    host: room.host,
    crewView: room.crewView,
    swap: room.swap,
    winter: room.winter,
    tactical: room.tactical,
    round: room.round,
    inBattle: !!room.battle,
    members: room.seats.map((s) => s.info),
  }
  tell(room, { type: 'room', room: snapshot })
}
function transferHost(room: Match) {
  const present = room.seats.filter(online)
  if (present.length && !present.some((s) => s.info.id === room.host)) room.host = present[0].info.id
}

const isView = (v: unknown): v is CrewView => v === 'first' || v === 'overhead'
function markerInput(data: unknown, view: CrewView): Designation | undefined {
  if (!data || typeof data !== 'object') return
  const x = data as Record<string, number>
  if (view === 'first') {
    if (isNumber(x.bearing, Math.PI + 0.001) && isNumber(x.elevation, 1.25))
      return { bearing: x.bearing, elevation: x.elevation }
  } else if (isNumber(x.x, 120) && isNumber(x.z, 120)) return { x: x.x, z: x.z }
}

// A crew has one physical vehicle. Missing orders brake the tracks or hold
// the turret relative to the hull, without cancelling the other station.
function combinedOrder(r: Match, fresh: (s: Seat) => Input | undefined): Input {
  const at = (role: Station) => {
    const s = r.seats.find((s) => s.peer && s.info.role === role)
    return s && fresh(s)
  }
  const driver = at('driver'),
    gunner = at('gunner')
  return {
    throttle: driver?.throttle ?? 0,
    steer: driver?.steer ?? 0,
    drive: driver?.drive,
    hold: !gunner || gunner.hold,
    fire: gunner?.fire ?? false,
    ammo: gunner?.ammo,
    lay: gunner?.lay,
    high: gunner?.high ?? false,
    target: gunner?.target ?? { x: 0, z: 0 },
  }
}

export class Rooms {
  private matches = new Map<string, Match>()
  private updates = 0
  get size() {
    return this.matches.size
  }

  private newCode() {
    let code: string
    do {
      code = Array.from({ length: 6 }, () => codeAlphabet[randomInt(codeAlphabet.length)]).join('')
    } while (this.matches.has(code))
    return code
  }
  private connect(peer: Peer, seat: Seat) {
    if (seat.peer && seat.peer !== peer) {
      const old = seat.peer
      old.seat = undefined
      reject(old, 'This tank was reconnected in another tab.', true)
      old.close()
    }
    seat.input = undefined
    seat.peer = peer
    seat.info.online = true
    peer.seat = seat
    const room = seat.room
    transferHost(room)
    send(peer, { type: 'welcome', code: room.code, id: seat.info.id, token: seat.secret })
    rosterUpdate(room)
    if (room.battle) {
      send(peer, terrain(room.battle))
      send(peer, { ...frame(room.battle), effects: [] })
    }
  }
  private enter(peer: Peer, data: Record<string, unknown>, now: number) {
    if (data.type !== 'create' && (typeof data.code !== 'string' || !validCode(data.code)))
      return reject(peer, 'Enter a six-character room code.', true)
    let room = this.matches.get(data.code as string)
    if (data.type === 'resume') {
      const seat = room?.seats.find((s) => !s.info.left && s.secret === data.token)
      if (!seat) return reject(peer, 'The room or your saved seat has expired.', true)
      return this.connect(peer, seat)
    }
    if (!isTank(data.tank)) return reject(peer, 'Choose an American tank.', true)
    if (data.type === 'create') {
      if (this.matches.size >= 10) return reject(peer, 'All patrols are busy. Try again shortly.', true)
      room = {
        code: this.newCode(),
        host: 0,
        seats: [],
        crewView: isView(data.crewView) ? data.crewView : undefined,
        winter: data.winter === true,
        tactical: data.tactical !== false,
        round: 0,
        revision: -1,
        lastActivity: now,
        startTime: now,
        ended: false,
      }
      this.matches.set(room.code, room)
    } else if (data.type !== 'join' || !room)
      return reject(peer, 'Room not found. Check the code or ask for a new invite.', true)
    if (room.battle)
      return reject(peer, 'This patrol has started. Join when the crew returns to the lobby.', true)
    if (room.crewView && room.seats.length >= stations.length)
      return reject(peer, 'All three Sherman stations are taken.', true)
    if (room.seats.length >= maxPlayers) return reject(peer, 'All four seats in this room are taken.', true)
    const id = callSigns.findIndex((_, id) => !room!.seats.some((s) => s.info.id === id))
    const raw =
      typeof data.name === 'string'
        ? data.name
            .trim()
            .replace(/[^a-zA-Z0-9 _-]/g, '')
            .slice(0, 14)
            .trim()
        : ''
    const name = raw || callSigns[id]
    const same = room.seats.some((s) => s.info.name.toLowerCase() === name.toLowerCase())
    const info: Member = {
      id,
      name: same ? name.slice(0, 11) + ' ' + (id + 1) : name,
      tank: room.crewView ? 'sherman' : data.tank,
      role: room.crewView
        ? stations.find((role) => !room!.seats.some((s) => s.info.role === role))
        : undefined,
      online: true,
      left: false,
    }
    const seat: Seat = { info, secret: token(), room, away: 0, received: now }
    room.seats.push(seat)
    room.lastActivity = now
    this.connect(peer, seat)
  }
  private release(s: Seat) {
    const r = s.room
    if (r.battle) {
      s.info.left = true
      if (!r.crewView) r.battle.withdraw(r.seats.indexOf(s))
    } else {
      r.seats = r.seats.filter((a) => a !== s)
    }
    if (!r.seats.some((a) => !a.info.left)) this.matches.delete(r.code)
    else {
      transferHost(r)
      rosterUpdate(r)
    }
  }
  disconnect(peer: Peer, now: number, voluntary = false) {
    const seat = peer.seat
    if (!seat || seat.peer !== peer) return
    peer.seat = undefined
    seat.peer = undefined
    seat.info.online = false
    seat.input = undefined
    seat.away = now
    if (seat.room.swap?.from === seat.info.id || seat.room.swap?.to === seat.info.id)
      seat.room.swap = undefined
    if (voluntary) this.release(seat)
    else {
      transferHost(seat.room)
      rosterUpdate(seat.room)
    }
  }
  handle(peer: Peer, payload: unknown, now: number) {
    if (!payload || typeof payload !== 'object' || Array.isArray(payload))
      return reject(peer, 'Invalid request.', true)
    const data = payload as Record<string, unknown>
    const seat = peer.seat
    if (!seat) return this.enter(peer, data, now)
    const r = seat.room
    if (data.type === 'leave') return this.disconnect(peer, now, true)
    if (data.type === 'stop') {
      seat.input = undefined
      return
    }
    if (data.type === 'mark') {
      const g = r.battle
      if (!g?.crew || r.ended || !g.player.hp) return
      const gunner = seat.info.role === 'gunner'
      if (
        seat.info.role !== 'commander' &&
        !(gunner && !r.seats.some((s) => s.peer && s.info.role === 'commander'))
      )
        return
      if (data.aim === null) {
        g.crew.mark = undefined
        return
      }
      if (now - (seat.lastMark ?? -Infinity) < 220) return
      const aim = markerInput(data.aim, g.crew.view)
      if (!aim) return
      // A lone gunner spots through the sight at its current position.
      const mark = designate(
        g,
        gunner && g.crew.view === 'first' ? { bearing: g.player.gun, elevation: g.crew.elevation } : aim,
        gunner
      )
      if (!mark) return reject(peer, 'Mark a point within spotting range.')
      seat.lastMark = now
      g.crew.mark = mark
      r.lastActivity = now
      return
    }
    if (data.type === 'input') {
      if (!r.battle || r.ended) return
      if (r.crewView && (seat.info.role !== data.role || seat.info.role === 'commander')) return
      const input = controls(data.input)
      if (!input) return
      if (r.crewView) {
        if (seat.info.role === 'gunner') {
          input.throttle = input.steer = 0
          input.drive = undefined
          const raw = data.input as Input
          if (r.crewView === 'first') {
            if (
              !raw.lay ||
              !isNumber(raw.lay.bearing, Math.PI + 0.001) ||
              !isNumber(raw.lay.elevation, 0.5)
            )
              return
            input.lay = { bearing: raw.lay.bearing, elevation: raw.lay.elevation }
          } else input.hold = raw.hold === true
        } else {
          input.fire = false
          if (r.crewView === 'first') input.drive = undefined
        }
      }
      seat.received = now
      seat.input = input
      if (input.fire || input.throttle || input.steer || input.drive?.strength) r.lastActivity = now
      return
    }
    if (data.type === 'station' && r.crewView && !r.ended && stations.includes(data.role as Station)) {
      const role = data.role as Station
      if (seat.info.role === role) return
      const occupant = r.seats.find((s) => s.info.role === role && !s.info.left)
      if (occupant && !occupant.peer) return reject(peer, 'That seat is reserved during reconnection.')
      if (occupant && !(r.swap?.from === occupant.info.id && r.swap.to === seat.info.id)) {
        if (r.swap && r.swap.from !== seat.info.id) return reject(peer, 'Another swap is pending.')
        r.swap = { from: seat.info.id, to: occupant.info.id }
        r.swapUntil = now + 20000
      } else {
        if (occupant) {
          occupant.info.role = seat.info.role
          occupant.input = undefined
        }
        seat.info.role = role
        seat.input = undefined
        r.swap = undefined
      }
      r.lastActivity = now
      rosterUpdate(r)
      return
    }
    if (data.type === 'cancel-swap' && r.swap && [r.swap.from, r.swap.to].includes(seat.info.id)) {
      r.swap = undefined
      rosterUpdate(r)
      return
    }
    if (data.type === 'select' && !r.crewView && !r.battle && isTank(data.tank)) {
      seat.info.tank = data.tank
    } else if (seat.info.id !== r.host) return reject(peer, 'Only the host can change the patrol.')
    else if (data.type === 'perspective' && !r.battle && r.crewView && isView(data.view))
      r.crewView = data.view
    else if (data.type === 'conditions' && !r.battle) {
      r.winter = data.winter === true
      r.tactical = data.tactical !== false
    } else if (data.type === 'start' && !r.battle) {
      if (!r.crewView && r.seats.filter(online).length < 2)
        return reject(peer, 'Invite at least one other player first.')
      r.seats = r.seats.filter(online)
      r.swap = undefined
      for (const s of r.seats) {
        s.input = undefined
        s.lastMark = undefined
      }
      const [first, ...wing] = r.seats.map((s) => s.info.tank)
      r.battle = new Battle(first, r.winter, wing, r.crewView)
      r.battle.tactical = r.tactical
      r.round++
      r.ended = false
      r.startTime = now
      r.revision = -1
    } else if (data.type === 'lobby' && r.battle && (r.ended || r.crewView)) {
      r.battle = undefined
      r.ended = false
      r.swap = undefined
      r.seats = r.seats.filter((s) => !s.info.left)
      for (const s of r.seats) s.input = undefined
    } else return
    r.lastActivity = now
    rosterUpdate(r)
    if (r.battle) this.broadcast(r)
  }
  private broadcast(r: Match) {
    const g = r.battle!
    if (g.terrainRevision !== r.revision) {
      tell(r, terrain(g))
      r.revision = g.terrainRevision
    }
    tell(r, frame(g))
    g.effects.length = 0
  }
  // One shared clock for the whole process. No timer per projectile, tank or socket.
  tick(now: number) {
    this.updates++
    for (const r of this.matches.values()) {
      for (const s of r.seats) if (!s.peer && !s.info.left && now - s.away > reconnectFor) this.release(s)
      if (now - r.lastActivity > expired || now - r.startTime > lifetime) {
        this.matches.delete(r.code)
        for (const s of r.seats)
          if (s.peer) {
            const peer = s.peer
            peer.seat = undefined
            s.peer = undefined
            reject(peer, 'This room has expired. Create a new patrol to play again.', true)
            peer.close()
          }
        continue
      }
      if (r.swap && now >= r.swapUntil!) {
        r.swap = undefined
        rosterUpdate(r)
      }
      const g = r.battle
      if (!g || r.ended || !r.seats.some(online)) continue
      const fresh = (s: Seat) => (s.peer && now - s.received < 450 ? s.input : undefined)
      const orders = r.crewView ? [combinedOrder(r, fresh)] : r.seats.map(fresh)
      g.stepTeam(1 / 60, orders)
      g.stepTeam(1 / 60, orders)
      r.ended = g.status === 'victory' || g.status === 'defeat'
      if (r.ended || this.updates % 2 === 0) this.broadcast(r)
    }
  }
}
