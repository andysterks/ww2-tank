import { angle, clamp, delta, dist, specs } from './data.ts'
import { degrees, designate, radians, sightRay, traceSight, type Station } from './crew.ts'
import { canSpot } from './stations.ts'
import type { Room } from './protocol.ts'
import type { Battle } from './sim.ts'
import type { View } from './render.ts'
import { icon } from './icons.ts'

const get = (id: string) => document.getElementById(id)!
function label(id: string, text: string) {
  const e = get(id)
  if (e.textContent !== text) e.textContent = text
}
const marks = Array.from({ length: 17 }, (_, i) => {
  const n = i - 8,
    d = Math.abs(n),
    x = n * 20
  if (!n) return ''
  const h = d % 2 ? 5 : 10
  return `<path d="M${x} ${-h}v${2 * h}"/>${d % 2 ? '' : `<text x="${x}" y="-16">${d * 2}</text>`}`
}).join('')

const glass = `<div id="glass"><div class="viewport"><i></i><i></i><i></i><i></i></div>
 <div class="shell-shadow"></div><div class="lens-mask"></div><div class="binocular-mask"></div>
 <svg id="cross" viewBox="-200 -120 400 240" aria-hidden="true">
  <g class="graduations"><path d="M-188 0h172M16 0h172M0 15v83"/>${marks}
  <path d="M-7 29H7M-11 47h22M-7 66H7M-11 86h22"/>
  <path d="M-200 0h64M136 0h64M0 82v38" stroke-width="4"/>
  </g>
  <path class="post" d="M-7 8 0 0l7 8" stroke-width="2.6"/>
  <circle r="1.8" class="dot"/>
 </svg>
 <svg id="spot-focus" viewBox="0 0 70 54" aria-hidden="true"><path d="M2 17V3h14m38 0h14v14M2 37v14h14m38 0h14V37M29 27h12m-6-6v12" fill="none" stroke="currentColor" stroke-width="2"/></svg>
 </div>`

const diagram = `<svg id="azimuth" viewBox="0 0 100 100" aria-label="Hull and turret directions">
  <circle cx="50" cy="50" r="47" fill="#090e0bea" stroke="#939c79"/>
  <circle cx="50" cy="50" r="42" fill="none" stroke="#d4cca676" stroke-width="4" stroke-dasharray="1.5 9.495"/>
  <path d="M50 3 45 13h10Z" fill="#f2eed8"/>
  <g id="hull-dial" fill="#859071" stroke="#171f17" stroke-width="1.4">
    <rect x="32" y="22" width="36" height="56" rx="6"/>
    <path d="M33 22h7v56h-7zm27 0h7v56h-7z" fill="#465040" stroke="#929d7f"/>
    <path d="M42 33 50 26l8 7M42 68h16m-16 4h16" fill="none" stroke="#f7efce" stroke-width="2"/>
  </g>
  <g id="gun-dial" stroke="#151e14" stroke-width="1.5" fill="#f6c766">
    <path d="M47 43V11h6v32" stroke-width="2"/><rect x="40" y="38" width="20" height="24" rx="8"/>
    <circle cx="50" cy="51" r="4.3" fill="#8f773f"/>
  </g>
 </svg>`

export function crewInstruments() {
  return `${glass}
 <div id="crew-readout" class="crew-instrument"><span id="crew-distance"></span><b id="crew-contact"></b></div>
 <div id="crew-heading" class="crew-instrument"></div>
 <div id="crew-nav" class="crew-instrument"><i></i><span></span></div>
 <div id="crew-traverse" class="crew-instrument"></div>
 <div id="crew-ammo" class="crew-instrument"></div>
 <div id="crew-jobs" class="crew-instrument">
   <button class="plate" id="crew-map" title="Tactical map [M]">${icon('overhead')}<small>Map</small></button>
   <button class="plate" id="center-sight" title="Center view [C]">${icon('first')}<small>Center</small></button>
   <button class="plate" id="zoom-sight" title="Change zoom [Z]">${icon('zoom')}<small id="magnification">1×</small></button>
   <button class="plate" id="follow-mark" title="Traverse to mark [G]" hidden>${icon('aim')}<small>To mark</small></button>
   <button class="plate" id="mark-target" title="Mark [F]">${icon('pin')}<small>Mark</small></button>
   <button class="plate" id="fire-gun" title="Fire [Space]">${icon('gunner')}<small>Fire</small></button>
 </div>
 <div id="crew-tips" class="crew-instrument"></div>
 <button class="crew-instrument plate" id="swap-review" hidden></button>
 <div class="crew-instrument" id="crew-rotation">${diagram}<span id="relative-gun"></span></div>`
}

const tips = {
  driver: 'WASD drive   ·   Drag to glance   ·   C center',
  gunner: 'Drag or arrows to aim   ·   Space fire   ·   Z zoom',
  commander: 'Drag or arrows to scan   ·   Click to mark   ·   Z binoculars',
}
const overheadTips = {
  driver: 'WASD drive   ·   Right drag to orbit',
  gunner: 'Aim and click to fire   ·   Space assist',
  commander: 'Click to mark   ·   X clear   ·   Right drag to orbit',
}
export function setInstruments(room: Room | undefined, role: Station | undefined, id: number) {
  const hud = get('hud')
  const live = !!room?.inBattle && !!role
  const first = live && room!.crewView === 'first'
  hud.classList.toggle('crew', live)
  hud.classList.toggle('first', first)
  hud.dataset.station = live ? role : ''
  get('mission').querySelector('h1')!.innerHTML = live
    ? `<button id="station-chooser" title="Change crew station [V]" aria-label="${role}, change crew station">${role}${icon('swap')}</button>`
    : 'Forest Patrol'
  get('mission').querySelector('.tag')!.textContent = live
    ? 'M4A3  /  ' + (first ? 'First person' : 'Overhead')
    : 'Ardennes   /   Belgium 1944'
  get('stick').setAttribute(
    'aria-label',
    first ? 'Drive forward, reverse and turn' : 'Drive in the direction you push'
  )
  if (!live || !room) return
  const marker = canSpot(room, role)
  get('mark-target').hidden = !marker || (!first && role === 'commander')
  get('fire-gun').hidden = role !== 'gunner' || !first
  get('crew-tips').textContent = (first ? tips : overheadTips)[role]
  const offer = room.swap?.to === id ? room.members.find((m) => m.id === room.swap?.from) : undefined
  get('swap-review').hidden = !offer
  if (offer) get('swap-review').textContent = offer.name + ' offers ' + offer.role + ' · Review'
}

export function drawInstruments(g: Battle, v: View, role: Station) {
  const p = g.player,
    eyes = v.optics
  const active = g.crew!
  const m = active.mark
  const gunner = role === 'gunner'
  const offset = delta(p.yaw, p.gun)
  label(
    'relative-gun',
    'GUN ' +
      (Math.abs(offset) < 0.01
        ? 'FWD'
        : (offset < 0 ? 'L ' : 'R ') + Math.round(Math.abs(offset) / radians) + '°')
  )
  get('hull-dial').setAttribute('transform', 'rotate(' + (p.yaw + v.rig.yaw) / radians + ' 50 50)')
  get('gun-dial').setAttribute('transform', 'rotate(' + (p.gun + v.rig.yaw) / radians + ' 50 50)')
  label(
    'crew-ammo',
    g.ammo + '   ·   ' + (p.faults.gun ? 'Jammed' : p.reload ? p.reload.toFixed(1) + ' s' : 'Ready')
  )
  get('follow-mark').hidden = !gunner || !m
  const marker = get('crew-nav')
  marker.hidden = !m
  if (m) {
    const pos = v.project(m, m.y)
    const rel = delta(-v.rig.yaw, angle(p, m))
    const behind = eyes && Math.cos(rel) <= 0
    const outside = behind || pos.x < 0 || pos.x > v.width
    const up = pos.y < 0,
      down = pos.y > v.screenH
    const x = outside ? ((eyes ? rel < 0 : pos.x < 0) ? 77 : v.width - 77) : clamp(pos.x, 77, v.width - 77)
    const y = outside ? v.screenH * 0.49 : clamp(pos.y, Math.min(110, v.screenH * 0.3), v.screenH - 85)
    marker.style.left = x + 'px'
    marker.style.top = y + 'px'
    marker.className =
      'crew-instrument ' +
      (outside ? (x < v.width / 2 ? 'to-left' : 'to-right') : up ? 'to-up' : down ? 'to-down' : '')
    const text = marker.querySelector('span')!
    const name = m.model ? specs[m.model].name : 'Mark'
    const note = name + ' · ' + Math.round(dist(m, p)) + ' m'
    text.hidden =
      !eyes &&
      !outside &&
      !up &&
      !down &&
      !!m.model &&
      g.enemies.some((u) => u.model === m.model && u.hp && u.spotted && dist(m, u) < u.radius)
    if (text.textContent !== note) text.textContent = note
  }
  if (!eyes) return
  const glass = get('glass')
  glass.classList.toggle('zoomed', eyes.zoom > 1)
  glass.classList.toggle('cracked', !!p.faults.optics)
  label('magnification', eyes.zoom + '×')
  label('crew-heading', degrees(eyes.yaw))
  const travel = delta(delta(p.yaw, p.gun), eyes.lay.bearing)
  const raising = active.elevation - eyes.lay.elevation
  const slewing = gunner && (Math.abs(travel) > 0.012 || Math.abs(raising) > 0.01)
  get('crew-traverse').hidden = !slewing
  if (slewing)
    label(
      'crew-traverse',
      Math.abs(travel) > 0.012
        ? (travel > 0 ? 'Traversing right  ' : 'Traversing left  ') +
            Math.ceil(Math.abs(travel) / radians) +
            '°'
        : raising > 0
          ? 'Lowering gun'
          : 'Raising gun'
    )
  if (role === 'driver') return
  if (gunner) {
    const ray = sightRay(p, p.gun, active.elevation)
    const hit = traceSight(g, ray, ray.range, true)
    const range = hit.obstacle || hit.target || hit.ground ? Math.round(hit.distance) + ' m' : '— m'
    const elevation = Math.round((active.elevation / radians) * 10) / 10
    label('crew-distance', range + '  /  ' + (elevation >= 0 ? '+' : '') + elevation.toFixed(1) + '°')
    const hint = hit.target?.squad && g.ammo === 'AP'
    get('HE').classList.toggle('recommended', !!hint)
    label(
      'crew-contact',
      hit.obstacle
        ? 'Cover'
        : hint
          ? 'Use HE'
          : hit.target
            ? hit.target.squad
              ? 'Rocket team'
              : hit.high
                ? 'Turret'
                : 'On target'
            : ''
    )
  } else {
    const info = designate(g, eyes.sight)
    label('crew-distance', info ? Math.round(dist(info, p)) + ' m' : '')
    label('crew-contact', info?.model ? specs[info.model].name : '')
  }
}
