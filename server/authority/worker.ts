import { randomBytes } from 'node:crypto'
import { parentPort } from 'node:worker_threads'
import { motionBytes, footMotionBytes } from './packets.ts'

// A single worker runs bounded fixed-step rooms. Never give WASM access to
// WASI, node:* modules, user-supplied code, sockets, clocks or file paths.
interface Simulation {
  memory: WebAssembly.Memory
  _initialize(): void
  init(mode: number, seed: number, previousLayout: number, steel: number): number
  version(): number
  address(): number
  join(steel: number): number
  leave(slot: number): number
  receive(slot: number, length: number): number
  tick(steps: number): number
  effect(): number
  frame(slot: number, baseline: number): number
}

export interface Request {
  id: number
  bytes?: Uint8Array
}
export interface Reply {
  id: number
  bytes?: Uint8Array
  close?: boolean
}

interface Room {
  sim: Simulation
  layout: number
  // The creator selects one ruleset per room. Patrol has no Ambush capability.
  ambush: 0 | 39 | 41 | 43
  code: string
  slots: number[]
  advanced: number
  published: number
  idle: number
  active: boolean
}

const alphabet = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'
const maxRooms = 4
const hello = 1,
  leave = 2,
  motion = 3,
  command = 4,
  error = 8,
  footMotion = 9
const mismatch = 1,
  missing = 2,
  full = 3,
  capacity = 4,
  expired = 5,
  unavailable = 6,
  invalid = 7,
  underway = 8

const trap = () => {
  throw Error('Unexpected libc host call')
}
function load(module: WebAssembly.Module) {
  const { exports } = new WebAssembly.Instance(module, {
    wasi_snapshot_preview1: { fd_close: trap, fd_seek: trap, fd_write: trap, poll_oneoff: trap },
  })
  const sim = exports as unknown as Simulation
  sim._initialize()
  return sim
}

export function serveRooms(bytes: Uint8Array<ArrayBuffer>) {
  const port = parentPort!
  const module = new WebAssembly.Module(bytes)
  const probe = load(module)
  const layout = probe.init(0, 1, 0, 0) >>> 0
  const previousLayout = load(module).init(0, 1, 1, 0) >>> 0
  const version = probe.version()
  const rooms = new Map<string, Room>()
  const assigned = new Map<number, Room>()
  const reply = (message: Reply) => port.postMessage(message)
  const reject = (id: number, why: number) => reply({ id, bytes: Uint8Array.of(error, why), close: true })
  const packet = (room: Room, size: number) => {
    if (size <= 0 || size > 16384) throw Error('Unexpected frame size')
    return new Uint8Array(room.sim.memory.buffer, room.sim.address(), size).slice()
  }
  function effects(room: Room) {
    let size
    while ((size = room.sim.effect())) {
      const bytes = packet(room, size)
      for (const id of room.slots) if (id) reply({ id, bytes })
    }
  }
  function publish(room: Room, baseline: boolean) {
    room.slots.forEach((id, slot) => {
      if (id) reply({ id, bytes: packet(room, room.sim.frame(slot, Number(baseline))) })
    })
    room.published = performance.now()
  }
  function end(room: Room, why: number) {
    rooms.delete(room.code)
    for (const id of room.slots)
      if (id) {
        assigned.delete(id)
        reject(id, why)
      }
  }
  function remove(room: Room, id: number) {
    const slot = room.slots.indexOf(id)
    assigned.delete(id)
    room.slots[slot] = 0
    if (!room.slots.some(Boolean)) {
      rooms.delete(room.code)
      return
    }
    const promote = room.sim.leave(slot)
    if (promote > 0) {
      room.slots[0] = room.slots[promote]
      room.slots[promote] = 0
    }
    publish(room, true)
    effects(room)
  }
  function admit(id: number, data: Uint8Array) {
    // Existing clients speak the original six-byte greeting. New clients
    // announce support for Ambush before the optional eight-byte room code.
    const extended = data.length === 7 || data.length === 15
    if (data[0] !== hello || (!extended && data.length !== 6 && data.length !== 14))
      return reject(id, invalid)
    if (extended && data[6] === 33) return reject(id, mismatch)
    // 38/39 and 40/41 retain their original road, gun sites and combat.
    // 42/43 use the open bend and the new shared pool of PaK sites.
    const requestedCapability = extended ? data[6] : 0
    // New clients use the same road and packet layout. A room with an
    // older participant must never apply damage from invisible steel.
    const steel = requestedCapability === 44 || requestedCapability === 45
    const capability = steel ? requestedCapability - 2 : requestedCapability
    const create = capability === 39 || capability === 41 || capability === 43
    if (extended && ![32, 38, 40, 42].includes(capability) && !(create && data.length === 7))
      return reject(id, invalid)
    const view = new DataView(data.buffer, data.byteOffset, data.length)
    const requested = view.getUint32(2, true)
    if (data[1] !== version || (requested !== layout && requested !== previousLayout))
      return reject(id, mismatch)
    const now = performance.now()
    let code = Buffer.from(data.subarray(extended ? 7 : 6)).toString('latin1')
    let room: Room
    if (code) {
      const found = rooms.get(code)
      if (!found) return reject(id, missing)
      if (found.layout !== requested) return reject(id, mismatch)
      if (found.ambush && capability + 1 !== found.ambush) return reject(id, mismatch)
      room = found
      const slot = room.sim.join(Number(steel))
      if (slot === -3) return reject(id, mismatch)
      if (slot === -2) return reject(id, underway)
      if (slot < 0) return reject(id, full)
      room.slots[slot] = id
    } else {
      if (rooms.size >= maxRooms) return reject(id, capacity)
      do {
        code = Array.from(randomBytes(8), (n) => alphabet[n & 31]).join('')
      } while (rooms.has(code))
      const sim = load(module)
      const ambush = create ? capability : 0
      const roomLayout = sim.init(
        ambush === 43 ? 3 : ambush === 41 ? 2 : ambush === 39 ? 1 : 0,
        randomBytes(4).readUInt32LE(),
        Number(requested === previousLayout),
        Number(steel)
      )
      if (roomLayout >>> 0 !== requested) return reject(id, unavailable)
      room = {
        sim,
        layout: requested,
        ambush,
        code,
        slots: ambush ? [id, 0, 0, 0, 0, 0] : [id, 0, 0],
        published: 0,
        advanced: now,
        idle: now,
        active: false,
      }
      rooms.set(code, room)
    }
    room.idle = now
    assigned.set(id, room)
    reply({
      id,
      bytes: Uint8Array.of(hello, version, ...Buffer.from(code), ...(room.ambush ? [room.ambush] : [])),
    })
    publish(room, true)
    effects(room)
  }
  port.on('message', ({ id, bytes }: Request) => {
    const room = assigned.get(id)
    try {
      if (!bytes || (bytes.length === 1 && bytes[0] === leave)) {
        if (room) remove(room, id)
        if (bytes) reply({ id, close: true })
        return
      }
      if (!room) return admit(id, bytes)
      const sample =
        (bytes[0] === motion && bytes.length === motionBytes) ||
        (room.ambush && bytes[0] === footMotion && bytes.length === footMotionBytes)
      if (!sample && (bytes[0] !== command || bytes.length !== 16)) return reject(id, invalid)
      new Uint8Array(room.sim.memory.buffer, room.sim.address(), bytes.length).set(bytes)
      const result = room.sim.receive(room.slots.indexOf(id), bytes.length)
      if (result < 0) return reject(id, invalid)
      if (result > 0) publish(room, true)
      if (bytes[0] === command || bytes.subarray(4, 12).some(Boolean) || bytes[3] & 4)
        room.idle = performance.now()
      effects(room)
    } catch {
      const existing = assigned.get(id) || room
      if (existing) end(existing, unavailable)
      else reject(id, unavailable)
    }
  })
  setInterval(() => {
    const now = performance.now()
    for (const room of rooms.values()) {
      try {
        if (now - room.idle > 600_000) {
          end(room, expired)
          continue
        }
        const elapsed = Math.min(100, now - room.advanced)
        const steps = Math.floor(elapsed / 10)
        if (steps === 0) continue
        room.advanced = now - (elapsed - steps * 10)
        const active = Boolean(room.sim.tick(steps))
        effects(room)
        if (room.active !== active || now - room.published >= (active ? 32 : 500)) publish(room, false)
        room.active = active
      } catch {
        end(room, unavailable)
      }
    }
  }, 8)
  port.postMessage({ version, layout })
}
