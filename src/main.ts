import './style.css'
import './coop.css'
import { soft } from './world.ts'
import { Battle, type Unit } from './sim.ts'
import { View, defaults } from './render.ts'
import { Hud, el, type Panel } from './hud.ts'
import { clamp, dist, offset, sight, type Allied, type Ammo, type Point } from './data.ts'
import { Connection, savedSeat } from './connection.ts'
import { invite, notice, readEntry, connecting, lobby, entry, share } from './lobby.ts'
import { validCode } from './protocol.ts'
import { icon } from './icons.ts'
import { Sound } from './sound.ts'
import { TouchDrive, stickHeading, stickStrength } from './drive.ts'

const canvas = el('world') as HTMLCanvasElement
let game = new Battle()
const sound = new Sound()
try {
  game.winter = localStorage.getItem('ardennes-season') === 'winter'
  game.tactical = localStorage.getItem('ardennes-enemy') !== 'relaxed'
} catch {
  /* Local file storage may be disabled. */
}
let view: View
try {
  view = new View(canvas, game)
} catch (error) {
  el('boot').textContent =
    '3D graphics unavailable. Enable WebGL 2 in Chrome or Edge, then reopen the game.'
  throw error
}
try {
  const setting = localStorage.getItem('ardennes-graphics')
  if (setting) view.setDetail(setting === 'detail')
} catch {
  /* The automatic device preset remains available. */
}
const hud = new Hud(game)
hud.reset(game)
type Screen = Panel | 'coop'
let panel: Screen | null = null,
  previous: Panel | null = null
let solo: Battle | undefined
const keys = new Set<string>()
let cursor = { x: innerWidth * 0.58, y: innerHeight * 0.42 }
let aiming = false,
  firing = false,
  quick = false,
  pending = 0,
  endDelay = 0,
  stick: number | undefined
const driving = new TouchDrive()
let joy = { x: 0, y: 0, power: 0 },
  locked: Point | Unit | undefined,
  highLock = false
type Drag = { x: number; y: number; startX: number; startY: number; moved: boolean; started: number }
const drags = new Map<number, Drag>()
const end = () => game.status === 'victory' || game.status === 'defeat'
const connection = new Connection({
  status(text) {
    show('coop')
    connecting(text!)
  },
  room(room, newGame) {
    hud.setRoom(room, connection.id)
    if (!room.inBattle) {
      show('coop')
      lobby(view, room, connection.id)
      view.update(game, 0)
    } else if (newGame) {
      solo ??= game
      switchGame(connection.replica!.game)
      if (!matchMedia('(pointer: coarse)').matches) hud.notify('Platoon deployed · Move or fire to start')
    } else if (panel && panel !== 'coop') hud.panel(panel, game, view)
  },
  error(text, fatal) {
    if (fatal) {
      restoreSolo()
      show('coop')
      entry(view, '', text)
      view.update(game, 0)
    } else if (panel === 'coop') notice(text)
    else hud.notify(text)
  },
  shot() {
    pending = 0
  },
})
function restoreSolo() {
  hud.setRoom()
  if (solo) {
    const saved = solo
    solo = undefined
    switchGame(saved)
  }
}
function leaveCoop() {
  const wasPlaying = !!solo
  const returnTo = previous
  connection.leave()
  restoreSolo()
  show(
    end() ? (game.status as Panel) : wasPlaying ? (game.status === 'playing' ? 'pause' : null) : returnTo
  )
}
function enterRoom(create: boolean) {
  const { name, code } = readEntry()
  if (!create && !validCode(code)) {
    notice('Enter the six-character code from the host.')
    el('room-code').focus()
    return
  }
  const tank = game.player.model as Allied
  connection.connect(
    create
      ? { type: 'create', name, tank, winter: game.winter, tactical: game.tactical }
      : { type: 'join', name, code, tank }
  )
}
function clear() {
  connection.stop()
  keys.clear()
  drags.clear()
  firing = quick = false
  pending = 0
  stick = undefined
  joy = { x: 0, y: 0, power: 0 }
  driving.stop()
  el('stick').classList.remove('active')
  el('nub').style.transform = ''
}
function show(mode: Screen | null) {
  if (mode === panel || (!mode && end())) return
  clear()
  previous = mode && (panel === 'pause' || panel === 'victory' || panel === 'defeat') ? panel : null
  panel = mode
  sound.pause(!!mode)
  el('hud').inert = !!mode
  if (mode) {
    if (mode === 'coop') entry(view)
    else hud.panel(mode, game, view)
    el('panel').scrollTop = 0
    if (mode === 'garage' || mode === 'coop') view.update(game, 0)
  } else el('modal').hidden = true
}
function back() {
  if (panel === 'coop') return leaveCoop()
  if (panel === 'victory' || panel === 'defeat') return
  show(previous ?? (end() ? (game.status as Panel) : null))
}
function restart(k: Allied) {
  const next = new Battle(k, game.winter)
  next.tactical = game.tactical
  switchGame(next)
}
function switchGame(next: Battle) {
  clear()
  sound.reset()
  game = next
  endDelay = 0
  view.reset(game)
  hud.reset(game)
  aiming = false
  locked = undefined
  cursor = { x: innerWidth * 0.58, y: innerHeight * 0.42 }
  show(null)
}
function mute() {
  sound.mute()
  el('sound').innerHTML = icon(sound.enabled ? 'audio' : 'silent')
  el('sound').setAttribute('aria-pressed', String(sound.enabled))
  hud.notify(sound.enabled ? 'Sound on' : 'Sound off')
}
function ammo(k: Ammo) {
  game.ammo = k
  hud.notify(k === 'AP' ? 'Armor piercing  ·  Tanks' : 'High explosive  ·  Infantry and cover')
}
function aimOverWall(q: Point | undefined) {
  return !!q && !('squad' in q && q.squad) && game.cover(q)?.kind === 'wall'
}
function orbit(dx: number, dy: number) {
  view.rig.yaw -= dx * 0.006
  view.rig.pitch = clamp(view.rig.pitch + dy * 0.005, 0.49, 1.49)
}
function zoom(amount: number) {
  view.rig.zoom = clamp(view.rig.zoom * Math.exp(amount), 21, 56)
}
function resetView() {
  view.rig = defaults()
}
function toggle(mode: Panel) {
  if (panel === mode) back()
  else if (!panel || panel === 'pause') show(mode)
}
document.addEventListener('click', (e) => {
  const button = (e.target as Element).closest('button')
  if (!button) return
  button.blur()
  if (button.dataset.vehicle) {
    connection.send({ type: 'select', tank: button.dataset.vehicle as Allied })
    return
  }
  if (button.dataset.setting && connection.room) {
    const value = button.dataset.setting
    const { winter, tactical } = connection.room
    connection.send({
      type: 'conditions',
      winter: value === 'Winter' || (value !== 'Autumn' && winter),
      tactical: value === 'Tactical' || (value !== 'Relaxed' && tactical),
    })
    return
  }
  if (button.dataset.tank) {
    restart(button.dataset.tank as Allied)
    return
  }
  switch (button.id) {
    case 'coop':
    case 'open-coop':
      show(connection.replica ? 'pause' : 'coop')
      break
    case 'new-instead':
      history.replaceState(null, '', location.pathname + location.search)
      entry(view, '')
      break
    case 'create-room':
    case 'join-room':
      enterRoom(button.id === 'create-room')
      break
    case 'start-patrol':
      void sound.start()
      connection.send({ type: 'start' })
      break
    case 'regroup':
      connection.send({ type: 'lobby' })
      break
    case 'copy-invite':
    case 'share-invite':
      if (connection.room) void share(connection.room.code, button.id === 'share-invite')
      break
    case 'leave-room':
    case 'cancel-connect':
      leaveCoop()
      break
    case 'forest':
    case 'winter':
    case 'relaxed':
    case 'tactical':
    case 'smooth':
    case 'detail': {
      const id = button.id
      const season = id === 'winter' || id === 'forest'
      const combat = id === 'relaxed' || id === 'tactical'
      if (combat) game.tactical = id === 'tactical'
      else if (season) game.winter = id === 'winter'
      else view.setDetail(id === 'detail')
      try {
        localStorage.setItem(
          combat ? 'ardennes-enemy' : season ? 'ardennes-season' : 'ardennes-graphics',
          id
        )
      } catch {
        /* Keep this setting in memory. */
      }
      for (const sibling of button.parentElement!.querySelectorAll('button'))
        sibling.setAttribute('aria-pressed', String(sibling === button))
      view.update(game, 0)
      break
    }
    case 'sound':
      mute()
      break
    case 'help':
    case 'guide':
      toggle('guide')
      break
    case 'pause':
      show('pause')
      break
    case 'tank':
    case 'garage':
      show(connection.replica ? 'pause' : 'garage')
      break
    case 'map':
      toggle('map')
      break
    case 'restart':
      restart(game.player.model as Allied)
      break
    case 'close':
    case 'resume':
      back()
      break
    case 'HE':
    case 'AP':
      ammo(button.id)
      break
    case 'brake':
      driving.stop()
      break
  }
})
window.addEventListener('keydown', (e) => {
  if (e.altKey || e.metaKey || e.ctrlKey) return
  if (panel === 'coop') {
    if (e.code === 'Escape') back()
    if (e.key === 'Enter' && e.target instanceof HTMLInputElement && !e.repeat) {
      e.preventDefault()
      enterRoom(e.target.id === 'callsign' && !readEntry().code)
    }
    return
  }
  if ((e.target as Element).matches('button') && ['Enter', 'Space'].includes(e.code)) return
  if (['Space', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight'].includes(e.code)) e.preventDefault()
  if (e.repeat) return
  if (!panel) void sound.start()
  switch (e.code) {
    case 'Escape':
    case 'KeyP':
      if (panel) back()
      else if (!end()) show('pause')
      return
    case 'KeyH':
      toggle('guide')
      return
    case 'KeyV':
      toggle(connection.replica ? 'pause' : 'garage')
      return
    case 'KeyM':
      toggle('map')
      return
    case 'KeyB':
      mute()
      return
  }
  if (panel || end() || !game.player.hp) return
  keys.add(e.code)
  if (e.code === 'Digit1') ammo('AP')
  if (e.code === 'Digit2') ammo('HE')
  if (e.code === 'KeyC') resetView()
  if (e.code === 'Space') {
    locked = nearest()
    highLock = aimOverWall(locked)
    pending = locked ? Math.max(1.18, game.player.reload + 0.46) : 1.18
  }
})
window.addEventListener('keyup', (e) => keys.delete(e.code))
window.addEventListener('resize', () => {
  view.resize()
  if (panel) view.update(game, 0)
  cursor = { x: innerWidth * 0.58, y: innerHeight * 0.42 }
  aiming = false
})
window.addEventListener('blur', () => {
  clear()
  if (!connection.replica && !panel && game.status === 'playing') show('pause')
})
document.addEventListener('visibilitychange', () => {
  if (document.hidden) clear()
})
canvas.addEventListener('contextmenu', (e) => e.preventDefault())
canvas.addEventListener(
  'wheel',
  (e) => {
    e.preventDefault()
    if (!panel) zoom(clamp(e.deltaY * 0.00115, -0.21, 0.21))
  },
  { passive: false }
)
function aimAt(e: PointerEvent) {
  cursor = { x: e.clientX, y: e.clientY }
  aiming = true
  locked = undefined
}
canvas.addEventListener('pointerdown', (e) => {
  if (panel || end()) return
  void sound.start()
  canvas.setPointerCapture(e.pointerId)
  if (e.pointerType === 'touch' || e.button !== 0) {
    const x = e.clientX,
      y = e.clientY
    drags.set(e.pointerId, {
      x,
      y,
      startX: x,
      startY: y,
      moved: drags.size > 0,
      started: performance.now(),
    })
    if (drags.size === 2) for (const d of drags.values()) d.moved = true
  } else {
    aimAt(e)
    firing = true
    pending = 1.16
  }
})
canvas.addEventListener('pointermove', (e) => {
  if (panel) return
  const d = drags.get(e.pointerId)
  if (!d) {
    if (e.pointerType === 'mouse' && !drags.size) aimAt(e)
    return
  }
  const x = e.clientX,
    y = e.clientY
  if (Math.hypot(x - d.startX, y - d.startY) > (e.pointerType === 'touch' ? 11 : 5)) d.moved = true
  if (drags.size === 2) {
    const other = [...drags.values()].find((a) => a !== d)!
    const old = Math.hypot(other.x - d.x, other.y - d.y),
      now = Math.hypot(other.x - x, other.y - y)
    zoom(Math.log(Math.max(1, old) / Math.max(1, now)))
  } else if (d.moved) orbit(x - d.x, y - d.y)
  d.x = x
  d.y = y
})
canvas.addEventListener('pointerup', (e) => {
  const d = drags.get(e.pointerId)
  if (d && !d.moved && e.pointerType === 'touch' && !panel && !end()) {
    const x = e.clientX,
      y = e.clientY
    const aim = view.aim(x, y, game)
    const label = hud.labels.findIndex((item) => {
      if (item.hidden) return false
      const rect = item.getBoundingClientRect()
      return x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom
    })
    const self = view.project(game.player, 1.4)
    const pressed = performance.now() - d.started > 410
    if (!game.player.hp) return drags.clear()
    if (label >= 0 || 'model' in aim.target || aim.precise || pressed || stick !== undefined) {
      aiming = false
      locked = label >= 0 ? game.enemies[label] : aim.target
      highLock = label < 0 ? aim.high : aimOverWall(locked)
      pending = 'model' in locked || aim.precise ? Math.max(1.18, game.player.reload + 0.46) : 1.18
    } else if (Math.hypot(self.x - x, self.y - y) < 32 || dist(aim.target, game.player) < 1.3) {
      driving.stop()
    } else if (!driving.go(game, aim.target)) {
      hud.notify('No clear route · Tap closer to the road')
    } else if (dist(driving.route.at(-1)!, aim.target) > 3) hud.notify('Route blocked · Stopping short')
  }
  drags.delete(e.pointerId)
  firing = false
})
canvas.addEventListener('pointercancel', (e) => {
  drags.delete(e.pointerId)
  firing = false
})
function steer(e: PointerEvent) {
  const r = el('stick').getBoundingClientRect(),
    dx = e.clientX - r.x - r.width / 2,
    dy = e.clientY - r.y - r.height / 2
  const travel = r.width * 0.305
  const distance = Math.hypot(dx, dy),
    len = Math.max(travel, distance)
  joy = { x: dx / len, y: dy / len, power: stickStrength(distance, r.width / 2) }
  el('nub').style.transform = 'translate(' + joy.x * travel + 'px,' + joy.y * travel + 'px)'
  el('stick').classList.toggle('active', joy.power > 0)
}
el('stick').onpointerdown = (e) => {
  if (stick !== undefined || end() || panel) return
  void sound.start()
  driving.stop()
  stick = e.pointerId
  el('stick').setPointerCapture(stick)
  steer(e)
}
el('stick').onpointermove = (e) => {
  if (stick === e.pointerId) steer(e)
}
function releaseStick(e: PointerEvent) {
  if (e.pointerId !== stick) return
  stick = undefined
  driving.stop()
  joy = { x: 0, y: 0, power: 0 }
  el('nub').style.transform = ''
  el('stick').classList.remove('active')
}
el('stick').onlostpointercapture = releaseStick
el('stick').onpointerup = releaseStick
el('stick').onpointercancel = releaseStick
el('shoot').onpointerdown = (e) => {
  void sound.start()
  el('shoot').setPointerCapture(e.pointerId)
  quick = true
  locked = nearest()
  highLock = aimOverWall(locked)
  pending = locked ? Math.max(1.18, game.player.reload + 0.46) : 1.18
}
el('shoot').onlostpointercapture = () => {
  quick = false
}
function nearest() {
  const sorted = game.enemies
    .filter((u) => u.spotted && u.hp && dist(u, game.player) < sight + u.radius)
    .sort((a, b) => dist(a, game.player) - dist(b, game.player))
  if (game.ammo === 'HE') {
    const infantry = sorted.find((u) => u.squad && game.blastReaches(u))
    if (infantry) return infantry
  }
  const shootable = sorted.filter((u) => {
    const o = game.cover(u, true)
    return !o || soft(o)
  })
  return shootable.find((u) => !game.cover(u, true)) ?? shootable[0] ?? sorted[0]
}
const key = (a: string, b?: string) => Number(keys.has(a) || (!!b && keys.has(b)))
function tick(dt: number) {
  connection.replica?.update(dt)
  if (
    !game.player.hp &&
    (keys.size || driving.order || pending || firing || quick || stick !== undefined)
  ) {
    clear()
    locked = undefined
  }
  const auto = quick || keys.has('Space')
  const p = game.player
  if (auto) {
    locked = nearest() ?? offset(p, p.yaw, 30)
    highLock = aimOverWall(locked)
  }
  if (locked && 'model' in locked && (!locked.hp || !locked.spotted)) {
    // A queued HE round can still clear the cover where we last saw the
    // team. Copy the coordinates so the reticle never follows a hidden unit.
    if (!auto && pending > 0 && locked.hp && locked.squad && game.ammo === 'HE' && locked.lastSeen) {
      const { x, z } = locked.lastSeen
      locked = { x, z }
      highLock = false
    } else {
      locked = undefined
      if (!auto) pending = 0
    }
  }
  const aim = locked
    ? { target: locked, high: highLock }
    : aiming
      ? view.aim(cursor.x, cursor.y, game)
      : { target: offset(p, p.yaw, 11), high: false }
  const throttle = key('KeyW', 'ArrowUp') - key('KeyS', 'ArrowDown')
  const turn = key('KeyD', 'ArrowRight') - key('KeyA', 'ArrowLeft')
  if (stick !== undefined)
    driving.manual(stickHeading(joy.x, joy.y, view.rig.yaw, view.rig.pitch), joy.power)
  if (throttle || turn) driving.stop()
  const input = {
    throttle,
    steer: turn,
    drive: throttle || turn ? undefined : driving.update(game, dt),
    fire: firing || pending > 0 || auto,
    ...aim,
  }
  orbit((key('KeyQ') - key('KeyE')) * dt * 220, 0)
  zoom((key('Minus') - key('Equal')) * dt)
  const before = game.fired
  if (connection.replica) {
    if (p.hp && !end() && !document.hidden) connection.drive(input, game.ammo)
  } else for (let t = dt; t > 0; t -= 1 / 90) game.step(Math.min(t, 1 / 90), input)
  pending = game.fired > before ? 0 : Math.max(0, pending - dt)
  sound.update(game, view.rig.yaw, dt)
  for (const e of game.effects) {
    hud.effect(e)
    view.fx.event(e)
    sound.play(e)
  }
  game.effects.length = 0
  view.update(game, dt)
  const ret = locked || !aiming ? view.project(aim.target, locked ? 1.5 : 0.07) : cursor
  hud.draw(game, view, dt, ret, aim.target, aim.high, pending > 0 && !!locked)
  hud.showDrive(p, view, driving)
  if (end() && (endDelay += dt) > 1.65) show(game.status as Panel)
}
let last = performance.now()
function animate(now: number) {
  const dt = clamp((now - last) * 0.001, 0, 0.1)
  last = now
  if (!panel) tick(dt)
  else if (connection.replica && panel !== 'coop') {
    game.effects.length = 0
    connection.replica.update(dt)
    if (panel === 'map') hud.chart.draw(el('largeMap') as HTMLCanvasElement, game, 0, true)
    if (end() && panel !== game.status) show(game.status as Panel)
  }
  requestAnimationFrame(animate)
}
view.update(game, 0)
tick(0)
el('boot').remove()
if (invite() || location.hash === '#coop') {
  const session = savedSeat(invite())
  if (session) connection.connect({ type: 'resume', ...session })
  else show('coop')
}
requestAnimationFrame(animate)
