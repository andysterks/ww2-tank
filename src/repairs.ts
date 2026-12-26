import { specs } from './data.ts'
import type { Unit } from './sim.ts'

export const faultTimes = { track: 7, gun: 9, engine: 15, ring: 10, optics: 12, fire: 3.5 }
export const repairDelay = 20
export const repairRate = 1
export const repairLimit = 0.75
export const fieldLimit = (u: Unit) => specs[u.model].hp * repairLimit

// Component work runs separately, so even an immobilized crew can fight back.
// Hull work needs a continuous quiet stop. We never lower a healthier tank to the cap.
export function repairHull(u: Unit, dt: number, moved: boolean, fired: boolean) {
  const cap = fieldLimit(u)
  if (u.hp >= cap || !u.hp) {
    u.repair = 0
    return
  }
  if (moved || fired || u.faults.fire) {
    u.repair = repairDelay
    return
  }
  const elapsed = Math.max(0, dt - u.repair)
  u.repair = Math.max(0, u.repair - dt)
  if (elapsed) u.hp = Math.min(cap, u.hp + elapsed * repairRate)
}
