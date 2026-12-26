import { bounds, specs, roster, clamp, delta, angle, offset, dist, type Point } from './data.ts'
import { type Battle, type Effect, type Unit, type Fault, faultNames } from './sim.ts'
import { faultTimes, fieldLimit, repairDelay, repairRate, repairLimit } from './repairs.ts'
import type { TouchDrive } from './drive.ts'
import { icon, badge, shell } from './icons.ts'
import { soft } from './world.ts'
import { crewGuide, myStation, stationPicker } from './stations.ts'
import { crewInstruments, drawInstruments, setInstruments } from './instruments.ts'
import { Chart } from './map.ts'
import { colors, type Room } from './protocol.ts'
import type { View } from './render.ts'
export const el = (id: string) => document.getElementById(id)!
export type Panel = 'pause' | 'garage' | 'guide' | 'map' | 'victory' | 'defeat'
const key = (label: string) => '<kbd>' + label + '</kbd>'
const control = (glyph: string, text: string) => '<span>' + glyph + ' ' + text + '</span>'
const pad = (n: number) => n.toString().padStart(2, '0')
const time = (n: number) => pad(Math.floor(n / 60)) + ':' + pad(Math.floor(n % 60))
function compass() {
  const headings = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW']
  return Array.from({ length: 217 }, (_, i) => {
    const deg = (i * 5 + 180) % 360
    return (
      '<i style="left:' +
      i * 20 +
      'px" class="' +
      (deg % 45 === 0 ? 'major' : deg % 15 === 0 ? 'mid' : '') +
      '">' +
      (deg % 45 === 0 ? headings[deg / 45] : deg % 15 === 0 ? deg : '') +
      '</i>'
    )
  }).join('')
}
const button = (id: string, title: string, svg: string) =>
  `<button class="square plate" id="${id}" title="${title}" aria-label="${title}">${svg}</button>`
const ammo = (he: boolean) =>
  `<button class="round plate" id="${he ? 'HE' : 'AP'}" title="${he ? 'High explosive · Infantry and foliage [2]' : 'Armor piercing · Tanks and guns [1]'}">${key(he ? '2' : '1')}${shell(he)}<strong>${he ? 'HE' : 'AP'}</strong></button>`
const guide = `<div class="guide">
 <div><h3>Driving</h3><p>${key('W')}${key('S')} Forward and reverse</p><p>${key('A')}${key('D')} Turn the hull</p><p>${key('Right drag')} Orbit and tilt</p><p>${key('Scroll')} Zoom · ${key('C')} Reset view</p><p>${key('M')} Map &nbsp; ${key('V')} Tanks &nbsp; ${key('Esc')} Pause</p></div>
 <div><h3>Gunnery</h3><p>${key('Mouse')} Aim · ${key('Left click')} Fire</p><p>${key('Space')} Aim at nearest and fire</p><p>${key('1')} AP · Flank heavy armor</p><p>${key('2')} HE · Infantry and cover</p><p>Hold fire for repeated shots. Aim high on the turret or low on the hull.</p></div>
 </div>
 `
const touchGuide = `<div class="guide">
 <div><h3>Driving</h3><p><b>Tap the ground</b> to drive there. Follow the dotted line. Press Stop or tap your tank to cancel.</p><p><b>Drag the stick</b> toward the direction you want to go. Pull back to reverse. Release to brake.</p><p>Drag the battlefield to orbit. Pinch to zoom.</p></div>
 <div><h3>Gunnery</h3><p><b>Tap an enemy</b> to fire, even while driving. Tap while reloading to queue the next shot. Hold the crosshair for repeated shots at a nearby enemy.</p><p>To shoot trees or empty ground, press and hold the spot for half a second, then release.</p><p>Use AP against tanks and HE against infantry and cover.</p></div>
 </div><div class="fieldnote">Tap the minimap to see the whole patrol area. Tap your tank's name to choose a vehicle and restart.</div>`
const notes = `<div class="fieldnote"><b>Spotting</b> &nbsp; Hills, trees and smoke hide enemies. A muzzle flash gives a position away. Hollow diamonds fade where you last saw a unit. Gold marks its reported patrol area.</div>
<div class="fieldnote"><b>Rocket teams</b> &nbsp; Watch where they run after a shot. Fire HE into cover to clear foliage, hit hidden troops and suppress nearby teams. AP must hit an individual soldier. A shot between them passes through.</div>
<div class="fieldnote"><b>Field repairs</b> &nbsp; Parts recover automatically. Stop for ${repairDelay} seconds without firing or taking damage to repair the hull. The crew restores ${repairRate} HP per second up to ${repairLimit * 100}%. Moving, firing or taking damage restarts the wait.</div>
<div class="fieldnote"><b>Conditions</b> &nbsp; Tactical enemies flank between shots. Relaxed gives you more reaction time. Change the difficulty and season in Pause for solo play, or have the host choose in the lobby for co-op. Roads and bridges are faster than mud, snow and steep ground.</div>`
function settings(g: Battle, v: View, online = false) {
  const choice = (id: string, txt: string, on: boolean) =>
    '<button type="button" id="' + id + '" aria-pressed="' + on + '">' + txt + '</button>'
  return `<div class="conditions">${
    online
      ? ''
      : `
    <div><span>Enemies</span><div role="group" aria-label="Enemies">${choice('relaxed', 'Relaxed', !g.tactical)}${choice('tactical', 'Tactical', g.tactical)}</div></div>
    <div><span>Season</span><div role="group" aria-label="Season">${choice('forest', 'Autumn', !g.winter)}${choice('winter', 'Winter', g.winter)}</div></div>`
  }
    <div><span>Graphics</span><div role="group" aria-label="Graphics">${choice('smooth', 'Smooth', !v.detail)}${choice('detail', 'Detailed', v.detail)}</div></div>
  </div>`
}
export class Hud {
  chart: Chart
  labels: HTMLElement[] = []
  private warnings: HTMLElement[] = []
  private friends: HTMLElement[] = []
  room?: Room
  me = -1
  floats: { e: Effect; node: HTMLElement; age: number }[] = []
  clock = 0
  constructor(game: Battle) {
    el('game').innerHTML = `
   <div class="vignette"></div><div id="damage"></div>
   <main id="hud">
   ${crewInstruments()}
   <header id="mission" class="plate">${badge}<div><div class="tag">Ardennes &nbsp; / &nbsp; Belgium 1944</div>
    <h1>Forest Patrol</h1>
    <div class="objective">${icon('goal')} Eliminate hostiles <b id="score">0 / 8</b></div></div>
   </header>
   <div id="bearing"><div id="tape">${compass()}</div><b></b></div>
   <div id="toolbar"><button id="coop" class="plate" title="Play co-op" aria-label="Play co-op">${icon('squad')}<span>Co-op</span></button>${button('sound', 'Sound [B]', icon('audio'))}${button('help', 'Field manual [H]', icon('help'))}${button('pause', 'Pause [Esc]', icon('pause'))}</div>
   <div id="spectate" class="plate" hidden></div>
   <svg id="drivePath" hidden aria-hidden="true"><polyline fill="none" stroke="#ffdd85" stroke-width="3.5" stroke-linecap="round" stroke-dasharray="2 10"/><g id="destination"><circle r="14" stroke="#fff4c8" stroke-width="2.5" fill="#8c632766"/><circle r="4" fill="#ffdd85"/></g><path id="direction" d="M-13 7 0 -4 13 7" fill="none" stroke="#ffdd85" stroke-width="5" stroke-linecap="round" stroke-linejoin="round"/></svg>
   <div id="squad-markers"></div><div id="markers"></div><div id="floats"></div>
   <div id="reticle"><svg viewBox="0 0 60 60" aria-hidden="true">
    <circle cx="30" cy="30" r="19" fill="none" stroke="currentColor" stroke-width="2" stroke-dasharray="21 8.85" stroke-dashoffset="-4.4"/>
    <path d="M30 1v15m0 28v15M1 30h15m28 0h15" stroke-width="2" stroke="currentColor"/>
    <circle cx="30" cy="30" r="2.6" fill="var(--gold)"/></svg><small id="blocked"></small></div>
   <div id="toast"></div><div id="edge" hidden>Patrol boundary &nbsp; • &nbsp; Turn back</div>
   <button id="tank" class="plate" title="Choose tank [V]">
    <div class="vehicle-name"><span id="model"></span><span class="change">${icon('swap')} ${key('V')}</span></div>
    <div class="hp">${icon('armor')}<div class="meter"><div id="health"></div></div><b id="hp"></b></div>
    <div class="numbers"><span><b id="speed">0</b> km/h</span><span id="role"></span><span id="caliber"></span></div>
    <div id="hull-work" hidden>${icon('wrench')}<span></span><i></i></div>
   </button>
   <div id="faults" class="plate" hidden>${icon('wrench')}<span></span><i></i></div>
   <div id="armament"><div id="load"><span id="status">READY</span><div><i id="progress"></i></div></div><div id="shells">${ammo(false)}${ammo(true)}</div></div>
   <div id="controls">${control(key('WASD'), 'Drive')}${control(icon('mouse'), 'Fire')}${control(icon('drag'), 'Orbit')}${control(icon('zoom'), 'Zoom')}</div>
   <button id="map" aria-label="Open tactical map" title="Tactical map [M]"><canvas width="360" height="360" id="radar"></canvas><i id="north">N</i><span>${key('M')}</span></button>
   <div id="touchTip">Tap ground to drive &nbsp; · &nbsp; Tap enemies to fire</div>
   <div id="stick" aria-label="Drive in the direction you push"><svg viewBox="0 0 100 100" aria-hidden="true"><path fill="currentColor" d="M44 12 50 5 56 12ZM44 88 50 95 56 88ZM12 44 5 50 12 56ZM88 44 95 50 88 56Z"/></svg><i id="nub"></i></div>
   <button id="brake" class="plate" hidden>■ &nbsp; Stop</button>
   <button id="shoot" aria-label="Fire at nearest enemy">${icon('aim')}</button>
   </main>
   <div id="modal" hidden><section id="panel" class="plate" role="dialog" aria-modal="true" aria-labelledby="heading"></section></div>`
    this.chart = new Chart(game)
  }
  private markers(game: Battle) {
    this.labels = []
    this.warnings = []
    el('markers').replaceChildren()
    for (const u of game.enemies) {
      const label = document.createElement('div')
      label.className = 'enemy'
      label.innerHTML = '<span>' + specs[u.model].name + '</span><div><i></i></div><b></b>'
      el('markers').append(label)
      this.labels.push(label)
      const warn = document.createElement('div')
      warn.className = 'threat'
      warn.innerHTML = '<b></b><span></span>'
      warn.hidden = true
      this.warnings.push(warn)
      el('markers').append(warn)
    }
    el('squad-markers').replaceChildren()
    this.friends = game.players.map((p, i) => {
      const node = document.createElement('div')
      node.className = 'friend'
      node.style.setProperty('--friend', colors[i])
      node.innerHTML = '<span></span><div><i></i></div>'
      node.hidden = true
      if (p !== game.player) el('squad-markers').append(node)
      return node
    })
  }
  setRoom(room?: Room, me = -1) {
    this.room = room
    this.me = me
    const playing = !!room?.inBattle
    el('hud').classList.toggle('online', playing)
    setInstruments(room, myStation(room, me), me)
    const menu = room?.crewView ? 'Crew menu' : 'Platoon menu'
    const label = playing ? menu : 'Play co-op'
    el('coop').setAttribute('title', label)
    el('coop').setAttribute('aria-label', label)
    el('coop').querySelector('span')!.textContent = room?.inBattle
      ? room.members.filter((m) => m.online).length + (room.crewView ? ' / 3' : ' / 4')
      : 'Co-op'
    el('tank').title = playing ? menu : 'Choose tank [V]'
    el('pause').title = playing ? menu + ' [Esc]' : 'Pause [Esc]'
    el('pause').setAttribute('aria-label', el('pause').title)
    el('touchTip').textContent = playing
      ? 'Move or fire to start the patrol'
      : 'Tap ground to drive  ·  Tap enemies to fire'
  }
  showDrive(p: Unit, v: View, drive: TouchDrive) {
    const route = drive.route,
      order = drive.order
    el('brake').hidden = !route.length
    const path = el('drivePath')
    path.toggleAttribute('hidden', !order)
    if (!order) return
    const start = v.project(p, 1)
    const pts = route.map((q) => v.project(q, 0.13))
    const end = pts.at(-1) ?? v.project(offset(p, order.heading, 4.1), 1)
    path
      .querySelector('polyline')!
      .setAttribute('points', pts.length ? [start, ...pts].map((q) => q.x + ',' + q.y).join(' ') : '')
    el('destination').setAttribute('transform', 'translate(' + end.x + ' ' + end.y + ')')
    el('destination').toggleAttribute('hidden', !pts.length)
    el('direction').toggleAttribute('hidden', !!pts.length)
    const a = (Math.atan2(end.x - start.x, start.y - end.y) * 180) / Math.PI
    el('direction').setAttribute('transform', 'translate(' + end.x + ' ' + end.y + ') rotate(' + a + ')')
  }
  private updateScore(game: Battle) {
    const score = el('score')
    const value = game.kills + ' / ' + game.enemies.length
    if (score.textContent !== value) score.textContent = value
  }
  reset(game: Battle) {
    // Switching battles can also return to a paused solo game. Its score
    // must be correct before the next animation frame, even if paused.
    this.updateScore(game)
    this.markers(game)
    const s = specs[game.player.model]
    el('model').textContent = s.name
    el('role').textContent = s.role
    el('caliber').textContent = s.gun
    this.floats = []
    el('floats').innerHTML = ''
    el('toast').className = ''
    el('damage').className = ''
    el('spectate').hidden = true
    el('hud').classList.remove('spectating')
  }
  notify(txt: string) {
    el('toast').textContent = txt
    el('toast').className = ''
    void el('toast').offsetWidth
    el('toast').className = 'show'
  }
  effect(e: Effect) {
    if (e.type === 'hurt') {
      el('damage').className = ''
      void el('damage').offsetWidth
      el('damage').className = 'show'
    }
    if (e.type === 'radio' && e.label) this.notify(e.label)
    if (this.room?.inBattle && this.room.crewView === 'first') {
      if (e.type === 'kill' && e.enemy) this.notify(e.label + ' destroyed')
      if (e.type === 'bail') this.notify('Crew bailed out')
      if (e.type === 'float' && e.label) this.notify(e.label)
      return
    }
    if (e.type === 'float' || e.type === 'kill' || e.type === 'bail') {
      const node = document.createElement('div')
      node.textContent = e.type === 'kill' ? '✦  ' + e.label + ' destroyed' : e.label!
      node.className = 'popup ' + (e.type === 'kill' ? 'kill' : e.enemy ? '' : 'taken')
      el('floats').append(node)
      this.floats.push({ node, e, age: 0 })
    }
  }
  draw(
    g: Battle,
    v: View,
    dt: number,
    cursor: { x: number; y: number },
    target: Point,
    high = false,
    queued = false
  ) {
    el('touchTip').hidden = g.status !== 'ready'
    this.clock += dt
    const p = g.player,
      s = specs[p.model],
      hp = p.hp / s.hp,
      load = 1 - p.reload / s.reload
    const spectating = !p.hp && g.status === 'playing'
    el('spectate').hidden = !spectating
    el('hud').classList.toggle('spectating', spectating)
    if (spectating) {
      const observer = this.room?.members[g.players.indexOf(g.focus)]
      el('spectate').textContent =
        'Watching ' + (observer?.name ?? 'ally') + '  ·  Returning in ' + Math.ceil(p.respawn) + 's'
    }
    this.friends.forEach((node, i) => {
      const friend = g.players[i],
        info = this.room?.members[i]
      if (!info || friend === p || friend.departed || !friend.hp) {
        node.hidden = true
        return
      }
      const pos = v.project(friend, 3.12)
      node.hidden = !pos.on || pos.y < 48
      if (node.hidden) return
      node.style.left = clamp(pos.x, 56, v.width - 56) + 'px'
      node.style.top = pos.y + 'px'
      const tag = info.name + (info.online ? '' : ' · Away')
      const name = node.querySelector('span')!
      if (name.textContent !== tag) name.textContent = tag
      node.querySelector('i')!.style.width = (friend.hp / specs[friend.model].hp) * 100 + '%'
    })
    const yaw = v.rig.yaw,
      deg = (360 - (((yaw * 180) / Math.PI) % 360)) % 360
    el('tape').style.transform = 'translateX(' + -(deg + 180) * 4 + 'px)'
    this.updateScore(g)
    el('edge').hidden = Math.max(Math.abs(p.x), Math.abs(p.z)) < bounds - 2.6
    el('health').style.width = hp * 100 + '%'
    el('health').style.background = hp > 0.5 ? '#a9d269' : hp > 0.25 ? '#f1bf53' : '#fc664d'
    el('hp').textContent = Math.ceil(hp * 100) + '%'
    const cap = fieldLimit(p)
    const work = el('hull-work')
    work.hidden = !p.hp || p.hp > cap
    const active = hp > 0 && p.hp < cap && !g.repair
    el('tank').classList.toggle('repairing', active)
    if (!work.hidden) {
      const label =
        p.hp >= cap
          ? 'Field limit · ' + repairLimit * 100 + '%'
          : active
            ? 'Hull · +' + repairRate + ' HP/s'
            : Math.abs(p.speed) > 0.01
              ? 'Stop to repair'
              : p.faults.fire
                ? 'Putting out fire'
                : 'Hull in ' + Math.ceil(p.repair) + 's'
      const text = work.querySelector('span')!
      if (text.textContent !== label) text.textContent = label
      work.querySelector('i')!.style.width =
        (g.repair ? 1 - p.repair / repairDelay : p.hp / cap) * 100 + '%'
    }
    el('speed').textContent = Math.round(Math.abs(p.speed) * 3.6).toString()
    if (g.crew)
      el('role').textContent =
        p.speed < -0.04
          ? 'Reverse'
          : p.speed < 0.04
            ? 'Neutral'
            : p.speed < 2
              ? 'Low'
              : p.speed < 4
                ? 'Drive'
                : 'Cruise'
    const faults = (Object.keys(p.faults) as Fault[]).filter((k) => p.faults[k] > 0)
    el('faults').hidden = faults.length === 0 || !p.hp
    if (faults.length) {
      el('faults').querySelector('span')!.textContent = faults
        .map((k) => faultNames[k] + ' · ' + p.faults[k].toFixed(1) + 's')
        .join('   /   ')
      const next = faults.reduce((a, b) => (p.faults[a] < p.faults[b] ? a : b))
      el('faults').querySelector('i')!.style.width =
        clamp(1 - p.faults[next] / faultTimes[next]) * 100 + '%'
    }
    el('status').textContent = p.faults.gun
      ? 'Jammed'
      : p.reload > 0
        ? (queued ? 'Queued · ' : '') + p.reload.toFixed(1) + ' S'
        : Math.abs(delta(p.gun, angle(p, target))) > 0.15
          ? 'Aiming'
          : 'Ready'
    el('progress').style.width = (p.faults.gun ? 0 : load) * 100 + '%'
    for (const type of ['AP', 'HE']) {
      el(type).classList.toggle('selected', type === g.ammo)
      el(type).setAttribute('aria-pressed', String(type === g.ammo))
    }
    if (g.crew && this.room) drawInstruments(g, v, myStation(this.room, this.me)!)
    if (v.optics) return
    const ret = el('reticle')
    ret.style.transform = 'translate(' + (cursor.x - 28) + 'px,' + (cursor.y - 28) + 'px)'
    const aiming = g.enemies.find(
      (u) => u.spotted && u.hp && (u === target || (u.squad && dist(u, target) < 1.5))
    )
    const block = aiming ? g.cover(target, high) : undefined
    const blastInRange = aiming?.squad && block && g.ammo === 'HE' && g.blastReaches(target, block)
    ret.className = block && !blastInRange ? 'blocked' : aiming ? 'locked' : ''
    const recommendHE = aiming?.squad && g.ammo === 'AP'
    el('blocked').textContent = recommendHE
      ? 'Use HE'
      : blastInRange
        ? 'Blast in range'
        : block
          ? soft(block)
            ? 'Foliage'
            : 'Blocked'
          : ''
    el('HE').classList.toggle('recommended', !!recommendHE)
    ret.style.opacity = p.reload > 0 ? '.61' : '1'
    this.chart.draw(el('radar') as HTMLCanvasElement, g, yaw)
    el('north').style.transform =
      'translate(-50%,-50%) rotate(' +
      yaw +
      'rad) translateY(calc(var(--mapSize)*-.49)) rotate(' +
      -yaw +
      'rad)'
    const reserved = g.enemies.some((u) => u.warning > 0)
      ? ['mission', 'tank', 'toolbar', 'map', 'stick', 'shoot', 'armament', 'brake', 'controls', 'faults']
          .map((id) => el(id).getBoundingClientRect())
          .filter((r) => r.width && r.height)
      : []
    const drawn: { x: number; y: number }[] = []
    const occupied = (x: number, y: number, w: number, h: number) =>
      reserved.some((r) => x + w >= r.left && x - w <= r.right && y + h >= r.top && y - h <= r.bottom)
    this.labels.forEach((label, i) => {
      const u = g.enemies[i],
        pos = v.project(u, u.model === 'squad' ? 2.16 : 3.39)
      label.hidden = !u.spotted || u.hp <= 0 || !pos.on || pos.y < 53
      if (u.warning && occupied(pos.x, pos.y - 24, 55, 24)) label.hidden = true
      const warn = this.warnings[i]
      warn.hidden = !label.hidden || u.hp <= 0 || !u.spotted || u.warning <= 0
      if (!warn.hidden) {
        // Inset from the screen edge as far as necessary to clear the stick,
        // fire button and minimap. Keep the pointer on the true bearing.
        const a = angle(p, u) + yaw
        const x = Math.sin(a),
          y = -Math.cos(a) * Math.sin(v.rig.pitch)
        let k = Math.min(
          (v.width * 0.5 - 42) / Math.max(0.01, Math.abs(x)),
          (v.screenH * 0.5 - 60) / Math.max(0.01, Math.abs(y))
        )
        let sx = v.width * 0.5 + x * k,
          sy = v.screenH * 0.5 + y * k
        while (
          k > 58 &&
          (occupied(sx, sy, 37, 37) || drawn.some((q) => Math.hypot(q.x - sx, q.y - sy) < 55))
        ) {
          k -= 9
          sx = v.width * 0.5 + x * k
          sy = v.screenH * 0.5 + y * k
        }
        drawn.push({ x: sx, y: sy })
        warn.style.left = sx + 'px'
        warn.style.top = sy + 'px'
        warn.querySelector('b')!.style.transform = 'rotate(' + Math.atan2(x, -y) + 'rad)'
        warn.querySelector('span')!.textContent = u.warning.toFixed(1) + 's'
      }
      if (label.hidden) return
      label.style.left = clamp(pos.x, 56, v.width - 56) + 'px'
      label.style.top = pos.y - 6 + 'px'
      label.classList.toggle('danger', u.warning > 0)
      label.classList.toggle('pinned', !!u.squad?.pinned)
      label.querySelector('i')!.style.width = (u.hp / specs[u.model].hp) * 100 + '%'
      label.querySelector('span')!.textContent =
        u.warning > 0
          ? '!  Firing in ' + u.warning.toFixed(1)
          : u.squad?.pinned
            ? 'Suppressed'
            : specs[u.model].name
    })
    this.floats = this.floats.filter((f) => {
      f.age += dt
      if (f.age > 1.61) {
        f.node.remove()
        return false
      }
      const q = v.project(f.e, 2.01)
      f.node.style.left = clamp(q.x, 120, v.width - 120) + 'px'
      f.node.style.top = q.y - 43 * f.age + 'px'
      f.node.style.opacity = String(clamp((1.61 - f.age) * 2))
      return true
    })
  }
  panel(mode: Panel, g: Battle, v: View) {
    const online = this.room?.inBattle
    const won = mode === 'victory',
      done = won || mode === 'defeat'
    const title = {
      victory: 'Forest secured',
      defeat: online && !g.crew ? 'Platoon knocked out' : 'Tank knocked out',
      guide: 'Field manual',
      map: 'Tactical map',
      garage: 'Choose your tank',
      pause: online ? (g.crew ? 'Crew menu' : 'Platoon menu') : 'Battle paused',
    }[mode]
    let html = ''
    const action = (id: string, svg: string, title: string, prime = false) =>
      `<button id="${id}" class="action ${prime ? 'prime' : ''}">${svg}${title}</button>`
    if (mode === 'garage') {
      v.preview()
      html =
        '<div class="cards">' +
        roster
          .map((m) => {
            const s = specs[m]
            return `<button class="card ${m === g.player.model ? 'active' : ''}" data-tank="${m}">
     <small>${s.role}${m === 'jumbo' ? ' · M4A3E2' : ''} ${m === g.player.model ? ' · Current' : ''}</small>
     <h3>${s.name}</h3><img alt="" src="${v.art.get(m)}">
     <dl><dt>Gun</dt><dd>${s.gun}</dd><dt>Patrol speed</dt><dd>${Math.round(s.speed * 3.6)} km/h</dd><dt>Reload</dt><dd>${s.reload.toFixed(1)} s</dd></dl>
     <div class="armor"><div>Armor · mm</div><span>Front</span><span>Side</span><span>Rear</span>
     <div>Hull</div>${s.hull.map((n) => '<b>' + n + '</b>').join('')}
     <div>Turret</div>${s.turret.map((n) => '<b>' + n + '</b>').join('')}</div>
     <strong>${g.status === 'playing' ? 'Restart with tank' : 'Deploy'}</strong>
    </button>`
          })
          .join('') +
        '</div>'
    } else if (mode === 'map') {
      html =
        '<canvas id="largeMap" width="768" height="768"></canvas><div class="legend"><span>▲ You</span>' +
        (g.crew?.view === 'first' ? '' : '<span>◆ Spotted</span><span>◇ Last seen</span>') +
        '<span>◆ Reported</span>' +
        (g.crew ? '<span>⊕ Crew mark</span>' : '') +
        (online && !g.crew ? '<span class="allies">▲ Allies</span>' : '') +
        '</div>'
    } else if (mode === 'guide')
      html =
        (g.crew && this.room
          ? crewGuide(this.room)
          : matchMedia('(pointer: coarse)').matches
            ? touchGuide
            : guide) + notes
    else if (online && this.room) {
      const host = this.room.host === this.me
      const team =
        g.crew && !done
          ? stationPicker(this.room, this.me)
          : g.players
              .map((p, i) => {
                const m = this.room!.members[i]
                if (g.crew)
                  return `<div><strong>Shared Sherman</strong><span>${p.fired} fired</span><b>${p.hits} hits</b></div>`
                const state = m.left
                  ? 'Left'
                  : !m.online
                    ? 'Offline'
                    : !p.hp
                      ? 'Knocked out'
                      : Math.ceil((100 * p.hp) / specs[p.model].hp) + '% hull'
                return `<div style="--friend:${colors[i]}"><strong>${m.name}${m.id === this.me ? ' · You' : ''}</strong><span>${specs[p.model].name}</span><b>${done ? p.fired + ' fired · ' + p.hits + ' hits' : state}</b></div>`
              })
              .join('')
      const again = host ? action('regroup', icon('squad'), 'Back to lobby', true) : ''
      html = `<p class="battle-note">${done ? g.kills + ' / ' + g.enemies.length + ' cleared  ·  ' + time(g.elapsed) : 'Battle continues  ·  ' + (g.tactical ? 'Tactical' : 'Relaxed') + '  /  ' + (g.winter ? 'Winter' : 'Autumn')}</p>
        ${g.crew && !done ? team : `<div class="battle-crew">${team}</div>`}
        ${done ? (host ? '' : '<p class="battle-note">Waiting for the host to return to the lobby</p>') : settings(g, v, true)}
        <div class="actions">${done ? again : action('resume', icon('play'), 'Resume', true) + action('guide', icon('help'), 'Field manual')}
        ${action('leave-room', icon('close'), 'Leave patrol')}</div>
        ${g.crew && !done && host ? action('regroup-live', icon('reset'), 'Return crew to lobby') : ''}`
    } else {
      html = `<div class="stats"><div><b>${g.kills} / ${g.enemies.length}</b>Hostiles cleared</div><div><b>${g.fired}</b>Shells fired</div><div><b>${time(g.elapsed)}</b>Mission time</div></div>
    ${done ? '' : settings(g, v)}
    <div class="actions">${done ? action('restart', icon('reset'), 'Play again', true) : action('resume', icon('play'), 'Resume', true)}
    ${action('garage', icon('swap'), 'Choose tank')}${action('open-coop', icon('squad'), 'Co-op')}
    ${!done ? action('guide', icon('help'), 'Field manual') + action('restart', icon('reset'), 'Restart') : ''}</div>`
    }
    el('panel').className = 'plate panel-' + mode
    el('panel').innerHTML =
      `${done ? '' : button('close', 'Back', icon('close'))}<div class="tag">Forest Patrol &nbsp; / &nbsp; Ardennes 1944</div><h2 id="heading">${title}</h2>${html}`
    if (mode === 'map') this.chart.draw(el('largeMap') as HTMLCanvasElement, g, 0, true)
    el('modal').hidden = false
  }
}
