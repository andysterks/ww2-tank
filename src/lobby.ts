import { stationPicker, teamView } from './stations.ts'
import QRCode from 'qrcode'
import { roster, specs, type Allied } from './data.ts'
import { icon, badge } from './icons.ts'
import { el } from './hud.ts'
import { colors, validCode, type Room } from './protocol.ts'
import type { View } from './render.ts'

const label = (name: string) => name.replace(/[^a-zA-Z0-9 _-]/g, '').slice(0, 14)
export const roomCode = (text: string) => text.trim().toUpperCase().replace(/[\s-]/g, '')
export function invite() {
  const code = roomCode(new URLSearchParams(location.hash.slice(1)).get('room') || '')
  return validCode(code) ? code : ''
}
export function readEntry() {
  const name = label((el('callsign') as HTMLInputElement).value).trim()
  const code = roomCode((el('room-code') as HTMLInputElement).value)
  try {
    localStorage.setItem('ardennes-callsign', name)
  } catch {
    /* optional */
  }
  return { name, code }
}
function storedName() {
  try {
    return label(localStorage.getItem('ardennes-callsign') ?? '')
  } catch {
    return ''
  }
}
function display(markup: string, mode: string) {
  const panel = el('panel')
  const oldTop = panel.className === 'plate co-panel ' + mode ? panel.scrollTop : 0
  panel.className = 'plate co-panel ' + mode
  panel.innerHTML = markup
  panel.scrollTop = oldTop
  el('modal').hidden = false
}
const close = `<button id="close" aria-label="Back" class="square">${icon('close')}</button>`
const status = '<div id="room-message" role="status" hidden></div>'
const caption = '<div class="tag">Forest Patrol &nbsp; / &nbsp; Private co-op</div>'
export function notice(text: string) {
  const node = el('room-message')
  if (!node) return
  node.hidden = !text
  node.textContent = text
}
function prepare(view: View) {
  view.preview()
}
export function entry(
  view: View,
  code = invite(),
  error = '',
  crew = location.hash === '#crew' || location.hash.endsWith('&crew=1')
) {
  prepare(view)
  const online = location.protocol.startsWith('http') && ['/', '/index.html'].includes(location.pathname)
  const invited = validCode(code)
  const tank = (model: Allied) => `<img src="${view.art.get(model)}" alt="">`
  display(
    `${close}${caption}
    <h2 id="heading">${crew ? (invited ? 'Join the crew' : 'Crew a Sherman') : invited ? 'Join the platoon' : 'Form a platoon'}</h2>
    ${invited ? '' : `<div class="seat-radio mode-radio" role="group" aria-label="Co-op mode"><button id="mode-platoon" aria-pressed="${!crew}">${icon('squad')} Platoon</button><button id="mode-crew" aria-pressed="${crew}">${icon('hull')} Crew Mode</button></div>`}
    <div class="co-art ${crew ? 'single-tank' : ''}" aria-hidden="true">${crew ? '' : tank('stuart') + tank('jumbo')}${tank('sherman')}</div>
    <p class="co-intro">${crew ? '2–3 players &nbsp; · &nbsp; One Sherman &nbsp; · &nbsp; First person or overhead' : '2–4 players &nbsp; · &nbsp; One tank each &nbsp; · &nbsp; Shared targets'}</p>
    ${
      online
        ? `<div class="co-form">
      <label for="callsign">Call sign <small>Optional</small></label>
      <input type="text" id="callsign" maxlength="14" autocapitalize="words" autocomplete="off" spellcheck="false" value="${storedName()}" placeholder="Use assigned call sign">
      ${invited ? '' : `<button id="create-room" class="action prime" data-crew="${crew}">${icon(crew ? 'hull' : 'squad')} ${crew ? 'Create crew room' : 'Create room'}</button><div class="co-divider">Or join a friend</div>`}
      <label for="room-code" class="visually-hidden">Room code</label>
      <div class="co-join"><input id="room-code" autocapitalize="characters" inputmode="text" maxlength="8" spellcheck="false" autocomplete="off" placeholder="Room code" value="${invited ? code : ''}">
      <button id="join-room" class="action ${invited ? 'prime' : ''}">${icon('play')} Join room</button></div>
      ${invited ? '<button class="text-link" id="new-instead">Create a different room</button>' : ''}</div>`
        : `<p class="co-intro">Open the online game to form a platoon.</p>
      <a class="action prime" href="https://tanks.sterkowitz.com/#${crew ? 'crew' : 'coop'}" target="_blank" rel="noopener">${icon('squad')} Open online co-op</a>`
    }
    ${status}`,
    'co-entry'
  )
  notice(error)
}
export function connecting(text: string) {
  display(
    `${close}${caption}<div class="co-radio">${badge}</div><h2 id="heading">${text}</h2><button id="cancel-connect" class="action">Cancel</button>`,
    'co-connecting'
  )
}
const link = (code: string, crew = false) => location.origin + '/#room=' + code + (crew ? '&crew=1' : '')
export async function share(code: string, native: boolean, crew = false) {
  const url = link(code, crew)
  try {
    if (native && navigator.share) {
      await navigator.share({
        title: 'Forest Patrol',
        text: crew ? 'Join my Sherman crew' : 'Join my tank platoon',
        url,
      })
      return
    }
    await navigator.clipboard.writeText(url)
    const button = el('copy-invite')
    if (!button) return
    const old = button.innerHTML
    button.textContent = 'Link copied'
    setTimeout(() => (button.innerHTML = old), 2000)
  } catch (error) {
    if (error instanceof DOMException && error.name === 'AbortError') return
    notice(url)
  }
}
export function lobby(view: View, room: Room, me: number) {
  prepare(view)
  const members = room.members
  const online = members.filter((m) => m.online).length
  const local = members.find((m) => m.id === me)!
  const host = room.host === me
  const crew = !!room.crewView
  const choice = (kind: 'season' | 'difficulty', first: string, second: string, on: boolean) =>
    `<div role="group" aria-label="${kind}">${[first, second].map((name, i) => `<button data-setting="${name}" aria-pressed="${on === !!i}" ${host ? '' : 'disabled'}>${name}</button>`).join('')}</div>`
  const list = Array.from({ length: 4 }, (_, i) => {
    const m = members[i]
    if (!m) return `<div class="empty-seat"><i>0${i + 1}</i><span>Open seat</span></div>`
    const name = m.name + (m.id === me ? ' · You' : '')
    return `<div class="occupied-seat" style="--friend:${colors[i]}"><i>0${i + 1}</i><strong>${name}</strong><span>${m.online ? specs[m.tank].role : 'Rejoining'}</span>${m.id === room.host ? '<b>Host</b>' : ''}</div>`
  }).join('')
  const tanks = roster
    .map(
      (k) => `<button data-vehicle="${k}" aria-pressed="${k === local.tank}">
    <img src="${view.art.get(k)}" alt=""><strong>${specs[k].name}</strong><span>${specs[k].role}</span></button>`
    )
    .join('')
  display(
    `${caption}<h2 id="heading">${crew ? 'Sherman crew' : 'Platoon lobby'}</h2>
     <div class="co-grid">
       <section class="co-invite">
         <canvas id="invite-qr" aria-label="Scan to join this room"></canvas>
         <div><div class="co-label">Room code</div><strong id="invite-code">${room.code}</strong>
         <div class="co-share"><button id="copy-invite" class="action">${icon('link')} Copy link</button>
         ${typeof navigator.share === 'function' ? `<button id="share-invite" class="action" aria-label="Share invite"><svg viewBox="0 0 24 24" stroke="currentColor" fill="none" stroke-width="2"><path d="m12 16V3m-5 5 5-5 5 5M5 12H3v9h18v-9h-2"/></svg></button>` : ''}</div></div>
       </section>
       ${crew ? `<section class="shared-preview"><img src="${view.art.get('sherman')}" alt="M4A3 Sherman"><div class="co-label">Crew aboard <b id="crew-count">${online} / 3</b></div></section>` : `<section class="co-roster"><div class="co-label">Tank crews <b id="crew-count">${online} / 4</b></div>${list}</section>`}
     </div>
     ${crew ? stationPicker(room, me) + teamView(room, host) : `<div class="co-label co-own">Your tank</div><div class="co-tanks">${tanks}</div>`}
     <div class="conditions co-conditions">${choice('season', 'Autumn', 'Winter', room.winter)}${choice('difficulty', 'Relaxed', 'Tactical', room.tactical)}</div>
     ${crew ? `<p class="seat-note">${online === 1 ? 'Invite friends or practice alone. Change stations in the crew menu.' : !members.some((m) => m.online && m.role === 'gunner') ? 'Gunner seat is open. Take it to fire the cannon.' : !members.some((m) => m.online && m.role === 'driver') ? 'Driver seat is open. Take it to move the tank.' : online === 2 ? 'The gunner can mark targets when the commander seat is open.' : 'One tank, one life. Move or fire to begin.'}</p>` : ''}
     <div class="co-actions">
       <button class="action" id="leave-room">Leave room</button>
       ${
         host
           ? `<button id="start-patrol" class="action prime" ${!crew && online < 2 ? 'disabled' : ''}>${icon('play')} ${crew && online === 1 ? 'Start practice' : online < 2 ? 'Waiting for a teammate' : 'Start patrol'}</button>`
           : `<div class="co-wait">${icon('signal')} Waiting for host</div>`
       }
     </div>${status}`,
    crew ? 'co-lobby co-crew' : 'co-lobby'
  )
  const qr = el('invite-qr') as HTMLCanvasElement
  void QRCode.toCanvas(qr, link(room.code, crew), {
    scale: 8,
    margin: 4,
    color: { dark: '#12201aff', light: '#fffef5ff' },
    errorCorrectionLevel: 'M',
  })
    .then(() => qr.removeAttribute('style'))
    .catch(() => notice('Share the room code or copy the invite link.'))
}
