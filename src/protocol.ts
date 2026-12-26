import type { Allied, Point } from './data.ts'
import type { Battle, Crater, Effect, Fault, Input, Scar, Shot, Smoke } from './sim.ts'
import type { Prop } from './world.ts'
import type { Squad } from './infantry.ts'

// Use the same version on the self-contained client and the server. A stale
// browser gets a reload prompt instead of silently misreading an update.
export const protocol = 2
export const maxPlayers = 4
export const codeAlphabet = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'
export const validCode = (code: string) =>
  code.length === 6 && [...code].every((c) => codeAlphabet.includes(c))
export const colors = ['#80e3e5', '#bcdf79', '#efa4ff', '#ffbf85']
export const callSigns = ['Able', 'Baker', 'Charlie', 'Dog']
export interface Member {
  id: number
  name: string
  tank: Allied
  online: boolean
  left: boolean
}
export interface Room {
  code: string
  host: number
  members: Member[]
  winter: boolean
  tactical: boolean
  inBattle: boolean
  round: number
}
export type Command =
  | { type: 'create'; name: string; tank: Allied; winter: boolean; tactical: boolean }
  | { type: 'join'; name: string; tank: Allied; code: string }
  | { type: 'resume'; code: string; token: string }
  | { type: 'select'; tank: Allied }
  | { type: 'conditions'; winter: boolean; tactical: boolean }
  | { type: 'start' | 'lobby' | 'leave' | 'stop' }
  | { type: 'input'; input: Input }
export interface Position extends Point {
  yaw: number
  gun: number
  hp: number
  speed: number
  reload: number
  traveled: number
  mud: number
  warning?: number
  targetSlot?: number
  wreck?: number
  abandoned?: boolean
  cookoff?: boolean
  faults?: Partial<Record<Fault, number>>
  trackSide?: number
  squad?: Pick<Squad, 'members' | 'pinned' | 'crouch' | 'spread'>
  scars?: Scar[]
  fired?: number
  hits?: number
  repair?: number
  respawn?: number
  departed?: boolean
}
export interface Frame {
  type: 'frame'
  elapsed: number
  status: Battle['status']
  kills: number
  allies: Position[]
  // Unseen living contacts are omitted until spotted by a crew.
  enemies: (Position | null)[]
  shots: (Omit<Shot, 'owner'> & { owner: number })[]
  smoke: Smoke[]
  effects: Effect[]
}
export interface Terrain {
  type: 'terrain'
  broken: number[]
  added: Prop[]
  craters: Crater[]
}
export type Message =
  | { type: 'welcome'; id: number; token: string; code: string }
  | { type: 'room'; room: Room }
  | { type: 'error'; message: string; fatal?: boolean }
  | Terrain
  | Frame
