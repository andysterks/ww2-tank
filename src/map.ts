import {
  bounds,
  mainRoad,
  southRoad,
  northRoad,
  westRoad,
  eastRoad,
  creek,
  dist,
  randomizer,
} from './data.ts'
import { viewRange } from './visibility.ts'
import type { Battle } from './sim.ts'
import { colors } from './protocol.ts'
const tau = Math.PI * 2
function disk(ctx: CanvasRenderingContext2D, x: number, y: number, r: number, color: string, fill = true) {
  ctx.beginPath()
  ctx.arc(x, y, r, 0, tau)
  if (fill) {
    ctx.fillStyle = color
    ctx.fill()
  } else {
    ctx.strokeStyle = color
    ctx.stroke()
  }
}
function baseMap(g: Battle) {
  const map = document.createElement('canvas')
  map.width = map.height = 1024
  const ctx = map.getContext('2d')!,
    rnd = randomizer(47)
  ctx.fillStyle = '#222e24'
  ctx.fillRect(0, 0, 1024, 1024)
  ctx.translate(512, 512)
  ctx.scale(7, 7)
  ctx.fillStyle = '#68704b'
  ctx.fillRect(-bounds, -bounds, bounds * 2, bounds * 2)
  for (const o of g.props.items) {
    if (o.kind === 'oak' || o.kind === 'pine') {
      disk(ctx, o.x, o.z, 2.7 * o.scale, '#343f2cc0')
      disk(ctx, o.x, o.z, 1.86 * o.scale, '#283e2ca6')
    }
  }
  for (let i = 0; i < 22000; i++)
    disk(ctx, rnd() * 120 - 60, rnd() * 120 - 60, 0.47, rnd() < 0.5 ? '#16271c27' : '#d7c38514')
  ctx.beginPath()
  for (let x = -60; x <= 60; x++) ctx.lineTo(x, creek(x))
  ctx.lineWidth = 3.9
  ctx.strokeStyle = '#6698a3'
  ctx.stroke()
  for (const f of [mainRoad, southRoad, northRoad, westRoad, eastRoad]) {
    const invert = f === southRoad || f === northRoad
    const side = f === westRoad || f === eastRoad
    ctx.beginPath()
    for (let i = side ? northRoad(f(0)) : -61; i <= (side ? southRoad(f(0)) : 61); i++) {
      const v = f(i)
      ctx.lineTo(invert ? i : v, invert ? v : i)
    }
    ctx.strokeStyle = '#a59166'
    ctx.lineWidth = f === mainRoad ? 5.1 : 3.8
    ctx.stroke()
    ctx.strokeStyle = '#d8bf8d'
    ctx.lineWidth = f === mainRoad ? 3.2 : 2
    ctx.stroke()
  }
  for (const o of g.props.items)
    if (o.kind === 'cabin' || o.kind === 'ruin') {
      ctx.save()
      ctx.translate(o.x, o.z)
      ctx.rotate(o.yaw)
      ctx.fillStyle = '#34281d'
      ctx.fillRect(-3, -2.6, 6, 5.2)
      ctx.restore()
    }
  for (let i = -60; i <= 60; i += 15) {
    ctx.strokeStyle = '#f3ebbf30'
    ctx.lineWidth = 0.23
    ctx.beginPath()
    ctx.moveTo(i, -60)
    ctx.lineTo(i, 60)
    ctx.moveTo(-60, i)
    ctx.lineTo(60, i)
    ctx.stroke()
  }
  ctx.lineWidth = 0.48
  ctx.strokeStyle = '#d4ab70'
  ctx.strokeRect(-bounds, -bounds, bounds * 2, bounds * 2)
  return map
}
export class Chart {
  image: HTMLCanvasElement
  constructor(game: Battle) {
    this.image = baseMap(game)
  }
  draw(canvas: HTMLCanvasElement, game: Battle, yaw: number, full = false) {
    const ctx = canvas.getContext('2d')!,
      p = game.focus
    const sight = viewRange(p)
    const half = canvas.width / 2,
      r = full ? 64 : 47,
      k = half / r
    ctx.save()
    ctx.clearRect(0, 0, canvas.width, canvas.height)
    ctx.translate(half, half)
    if (!full) {
      ctx.beginPath()
      ctx.arc(0, 0, half, 0, tau)
      ctx.clip()
    }
    const ox = full ? 0 : p.x,
      oz = full ? 0 : p.z
    ctx.rotate(yaw)
    ctx.fillStyle = '#1b251e'
    ctx.fillRect(-half * 2, -half * 2, half * 4, half * 4)
    ctx.drawImage(this.image, (-512 / 7 - ox) * k, (-512 / 7 - oz) * k, (1024 / 7) * k, (1024 / 7) * k)
    ctx.fillStyle = '#0d191b40'
    ctx.fillRect(-half * 2, -half * 2, half * 4, half * 4)
    ctx.translate((p.x - ox) * k, (p.z - oz) * k)
    ctx.lineWidth = full ? 2 : 1.5
    ctx.setLineDash([5, 6])
    disk(ctx, 0, 0, sight * k, '#f8f3cf80', false)
    ctx.setLineDash([])
    if (!full) {
      ctx.beginPath()
      ctx.moveTo(0, 0)
      ctx.arc(0, 0, k * sight, -yaw - 2.29, -yaw - 0.85)
      ctx.closePath()
      ctx.fillStyle = '#fffbc026'
      ctx.fill()
    }
    for (const u of game.enemies) {
      if (!u.hp) continue
      // In first person the paper map shows the mission briefing. Only an
      // explicit mark places a live report on the map for the other seats.
      const limited = game.crew?.view === 'first'
      const spotted = !limited && u.spotted
      const age = u.lastSeen ? game.elapsed - u.lastSeen.time : Infinity
      const ghost = !limited && !spotted && age < 7
      const location = spotted ? u : ghost ? u.lastSeen! : u.home
      let dx = location.x - p.x,
        dz = location.z - p.z,
        d = dist(location, p)
      if (!full && d > r - 4) {
        dx *= (r - 4) / d
        dz *= (r - 4) / d
      }
      ctx.save()
      ctx.translate(dx * k, dz * k)
      ctx.rotate(-yaw + Math.PI / 4)
      ctx.fillStyle = spotted ? '#ff5841' : '#e8b85a'
      ctx.strokeStyle = spotted ? '#47170f' : '#473314'
      ctx.lineWidth = full ? 3 : 2
      const a = full ? 8 : spotted ? 7 : 4.8
      if (ghost) {
        ctx.globalAlpha = 1 - age / 7
        ctx.strokeStyle = '#ffdfaf'
        ctx.lineWidth = full ? 3 : 2
        ctx.strokeRect(-a - 2, -a - 2, 2 * a + 4, 2 * a + 4)
        ctx.fillStyle = '#ff8e52'
        ctx.fillRect(-a * 0.5, -a * 0.5, a, a)
      } else {
        ctx.fillRect(-a, -a, 2 * a, 2 * a)
        ctx.strokeRect(-a, -a, 2 * a, 2 * a)
      }
      ctx.restore()
    }
    for (const [slot, u] of game.players.entries()) {
      if (u === p || u.departed) continue
      const extent = Math.min(1, (r - 4) / Math.max(1, dist(p, u)))
      ctx.save()
      ctx.translate((u.x - p.x) * k * extent, (u.z - p.z) * k * extent)
      ctx.rotate(u.yaw)
      ctx.fillStyle = u.hp ? colors[slot] : '#8a9687'
      ctx.strokeStyle = '#122722'
      ctx.lineWidth = 3
      ctx.beginPath()
      ctx.moveTo(0, -15)
      ctx.lineTo(10, 10)
      ctx.lineTo(0, 6)
      ctx.lineTo(-10, 10)
      ctx.closePath()
      ctx.stroke()
      ctx.fill()
      ctx.restore()
    }
    if (game.crew) {
      const m = game.crew.mark
      if (m) {
        ctx.save()
        ctx.translate((m.x - p.x) * k, (m.z - p.z) * k)
        ctx.rotate(-yaw)
        disk(ctx, 0, 0, 15, '#301e0a', false)
        ctx.lineWidth = 3
        disk(ctx, 0, 0, 14, '#ffe68a', false)
        ctx.beginPath()
        ctx.moveTo(-20, 0)
        ctx.lineTo(20, 0)
        ctx.moveTo(0, -20)
        ctx.lineTo(0, 20)
        ctx.strokeStyle = '#ffe68a'
        ctx.stroke()
        ctx.restore()
      }
      ctx.save()
      ctx.rotate(p.gun)
      ctx.beginPath()
      ctx.moveTo(0, 0)
      ctx.lineTo(0, -37)
      ctx.lineWidth = 6
      ctx.strokeStyle = '#19170b'
      ctx.stroke()
      ctx.lineWidth = 3
      ctx.strokeStyle = '#ffcb63'
      ctx.stroke()
      ctx.restore()
    }
    ctx.rotate(p.yaw)
    ctx.beginPath()
    ctx.moveTo(0, -21)
    ctx.lineTo(14, 16)
    ctx.lineTo(0, 10)
    ctx.lineTo(-14, 16)
    ctx.closePath()
    ctx.lineWidth = 4
    ctx.strokeStyle = '#142826'
    ctx.stroke()
    ctx.fillStyle = '#f6f5db'
    ctx.fill()
    ctx.restore()
  }
}
