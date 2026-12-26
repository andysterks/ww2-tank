import { protocol, type Command, type Message, type Room } from './protocol.ts'
import { Replica } from './replica.ts'
import type { Input } from './sim.ts'
import type { Ammo } from './data.ts'

type Session = { code: string; token: string }
type Hooks = {
  status: (notice?: string) => void
  room: (room: Room, gameChanged: boolean) => void
  error: (text: string, fatal: boolean) => void
  shot: () => void
  synced: () => void
}
const key = 'ardennes-seat'
export function savedSeat(code: string) {
  try {
    const saved = JSON.parse(sessionStorage.getItem(key) ?? 'null') as Session | null
    return saved?.code === code ? saved : undefined
  } catch {
    return undefined
  }
}
function remember(seat?: Session, crew = false) {
  try {
    if (seat) sessionStorage.setItem(key, JSON.stringify(seat))
    else sessionStorage.removeItem(key)
    history.replaceState(
      null,
      '',
      location.pathname + location.search + (seat ? '#room=' + seat.code + (crew ? '&crew=1' : '') : '')
    )
  } catch {
    /* Invites and in-memory reconnection work without browser storage. */
  }
}

export class Connection {
  room?: Room
  replica?: Replica
  id = -1
  private session?: Session
  private socket?: WebSocket
  private attempt = 0
  private timer = 0
  private sentAt = 0
  private lastFire = false
  private lastAmmo?: Ammo
  private awaiting = false
  private hooks: Hooks
  constructor(hooks: Hooks) {
    this.hooks = hooks
  }
  send(cmd: Command) {
    if (this.socket?.readyState === WebSocket.OPEN && this.socket.bufferedAmount < 16384)
      this.socket.send(JSON.stringify({ ...cmd, version: protocol }))
  }
  stop() {
    if (this.replica) this.send({ type: 'stop' })
    this.lastFire = false
    this.sentAt = 0
  }
  drive(input: Input, ammo: Ammo) {
    if (!this.replica || this.awaiting) return
    const now = performance.now()
    if (now - this.sentAt < 48 && input.fire === this.lastFire && ammo === this.lastAmmo) return
    this.lastFire = input.fire
    this.lastAmmo = ammo
    this.sentAt = now
    this.send({
      type: 'input',
      role: this.room?.members.find((m) => m.id === this.id)?.role,
      input: { ...input, ammo, target: { x: input.target.x, z: input.target.z } },
    })
  }
  leave() {
    window.clearTimeout(this.timer)
    if (this.room) this.send({ type: 'leave' })
    this.session = undefined
    this.room = undefined
    this.replica = undefined
    this.id = -1
    this.attempt = 0
    this.awaiting = false
    const ws = this.socket
    this.socket = undefined
    ws?.close()
    remember()
  }
  connect(cmd: Command) {
    if (cmd.type === 'resume') this.session = { code: cmd.code, token: cmd.token }
    this.awaiting = true
    this.hooks.status(cmd.type === 'resume' ? 'Reconnecting to your tank…' : 'Contacting patrol…')
    const socket = new WebSocket(
      (location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + '/ws'
    )
    this.socket = socket
    const timeout = window.setTimeout(() => socket.close(), 8000)
    socket.onopen = () => {
      if (this.socket === socket) this.send(cmd)
    }
    socket.onmessage = (event) => {
      if (this.socket !== socket) return
      const msg = JSON.parse(event.data) as Message
      switch (msg.type) {
        case 'welcome':
          clearTimeout(timeout)
          this.id = msg.id
          this.session = { code: msg.code, token: msg.token }
          this.attempt = 0
          break
        case 'room': {
          const newGame =
            msg.room.inBattle && (this.awaiting || !this.replica || msg.room.round !== this.room?.round)
          if (this.awaiting) remember(this.session, !!msg.room.crewView)
          this.room = msg.room
          if (newGame) this.replica = new Replica(msg.room, this.id)
          if (!msg.room.inBattle) this.replica = undefined
          this.awaiting = false
          this.hooks.room(msg.room, newGame)
          break
        }
        case 'terrain':
          this.replica?.terrain(msg)
          break
        case 'frame': {
          if (!this.replica) return
          const shots = this.replica.game.fired
          const initial = !this.replica.ready
          this.replica.frame(msg)
          if (initial) this.hooks.synced()
          if (this.replica.game.fired > shots) this.hooks.shot()
          break
        }
        case 'error':
          if (msg.fatal) this.leave()
          this.hooks.error(msg.message, !!msg.fatal)
          break
      }
    }
    socket.onclose = () => {
      clearTimeout(timeout)
      if (this.socket !== socket) return
      if (this.session && this.attempt < 10) {
        this.awaiting = true
        this.hooks.status('Signal lost. Reconnecting…')
        const delay = Math.min(4000, 500 * 2 ** this.attempt++)
        this.timer = window.setTimeout(() => {
          if (this.session) this.connect({ type: 'resume', ...this.session })
        }, delay)
      } else {
        this.leave()
        this.hooks.error('Could not connect to co-op. Check your signal and try again.', true)
      }
    }
  }
}
