import { stations, stationName, type Station } from './crew.ts'
import type { Room } from './protocol.ts'
import { icon } from './icons.ts'

const job = { driver: 'Drive & position', gunner: 'Aim & fire', commander: 'Spot & mark' }
export const myStation = (r: Room | undefined, id: number) => r?.members.find((m) => m.id === id)?.role
export function canSpot(r: Room, role: Station) {
  return (
    role === 'commander' ||
    (role === 'gunner' && !r.members.some((m) => m.online && m.role === 'commander'))
  )
}
export function stationPicker(r: Room, id: number) {
  const { members, swap } = r
  const current = myStation(r, id)!
  const cards = stations
    .map((role) => {
      const m = members.find((m) => !m.left && m.role === role)
      const here = current === role
      const reserved = m && !m.online
      const accepting = m && swap?.from === m.id && swap.to === id
      const action = here
        ? 'Your seat'
        : reserved
          ? 'Rejoining'
          : m
            ? accepting
              ? 'Accept swap'
              : swap?.from === id && swap.to === m.id
                ? 'Requested'
                : 'Request swap'
            : 'Take seat'
      const title = m ? m.name + (m.id === r.host ? ' · Host' : '') : 'Open'
      return `<button class="crew-seat" data-role="${role}" aria-label="${stationName(role)}, ${title}, ${action}" aria-pressed="${here}" ${here || reserved ? 'disabled' : ''}>
    ${icon(role)}<strong>${stationName(role)}</strong><small>${job[role]}</small><span>${title}</span><b>${action}</b></button>`
    })
    .join('')
  let message = ''
  if (swap && (swap.from === id || swap.to === id)) {
    const other = members.find((m) => m.id === (swap.from === id ? swap.to : swap.from))!
    const request = swap.to === id
    message = `<div class="swap-prompt">${request ? other.name + ' offers ' + stationName(other.role!) : 'Waiting for ' + other.name}
     ${request ? `<button data-role="${other.role}">Accept</button>` : ''}
     <button id="cancel-swap">${request ? 'Decline' : 'Cancel'}</button></div>`
  }
  return `<div class="crew-seats">${cards}</div>${message}`
}

export function teamView(r: Room, host: boolean) {
  return `<div class="team-view"><span class="co-label">Team view</span>
   <div class="seat-radio" role="group" aria-label="Team view">
   ${(['first', 'overhead'] as const).map((v) => `<button data-view="${v}" aria-pressed="${v === r.crewView}" ${host ? '' : 'disabled'}>${icon(v)}${v === 'first' ? 'First person' : 'Overhead'}</button>`).join('')}
   </div></div>`
}

export function crewGuide(r: Room) {
  const first = r.crewView === 'first'
  return `<div class="guide crew-guide">
   <div><h3>${icon('driver')} Driver</h3>
   <p><b>W / S</b> Forward and reverse. <b>A / D</b> Turn the hull. Release to brake.</p>
   <p>${first ? 'Drag to glance through the port. C faces forward. On touch push the stick up or down to drive, left or right to turn.' : 'Tap ground to drive there or steer using the stick. Tap Stop to brake.'}</p></div>
   <div><h3>${icon('gunner')} Gunner</h3>
   <p>${first ? 'Drag or use the arrow keys to traverse and elevate. Hold Shift for fine control. Click or press Space to fire through the crosshair.' : 'Aim and fire with the mouse, tap an enemy or hold Space to engage the nearest target.'}</p>
   <p><b>1 / 2</b> AP or HE. <b>G</b> Turn toward the last mark. Check your sight before firing.</p></div>
   <div><h3>${icon('commander')} Commander</h3>
   <p>${first ? 'Drag or use arrows to scan. Zoom with Z, wheel or right click. Click or press F to mark the center of the view.' : 'Orbit with Q / E or drag. Click or tap to mark a target or ground.'}</p>
   <p>Gold marks last 12 seconds and stay where placed. X clears the mark. The gunner can mark with F when there is no commander.</p></div>
   <div><h3>${icon('squad')} One Sherman</h3><p>The hull, gun and score are shared. The driver turns the turret with the hull. Watch the compass and gun bearing.</p>
   <p>Tap the station name to change seats. Keys <b>3 / 4 / 5</b> take an open driver, gunner or commander seat. Teammates must accept swaps. The battle continues in the menu.</p></div>
   </div>`
}
