import test from 'node:test'
import assert from 'node:assert/strict'
import { Rooms } from '../server/rooms.ts'
import { Replica } from '../src/replica.ts'
import { TouchDrive } from '../src/drive.ts'
import { dist, sight } from '../src/data.ts'
import { soft } from '../src/world.ts'
import { path } from './patrol.mjs'

// Each browser uses only its own received snapshots to steer, spot and fire.
// Run accelerated patrols with the same 15 Hz state updates as a live room.
function driver(rosterIndex) {
  const orders = [...path]
  if (rosterIndex % 2) orders.splice(3, 15, ...orders.slice(3, 18).reverse())
  const drive = new TouchDrive()
  let target = 0,
    limit = 7
  return {
    send(bytes) {
      const m = JSON.parse(bytes)
      if (m.type === 'welcome') {
        this.code = m.code
        this.id = m.id
      }
      if (m.type === 'room') {
        this.room = m.room
        if (m.room.inBattle && !this.view) this.view = new Replica(m.room, this.id)
        if (!m.room.inBattle) this.view = undefined
      }
      if (m.type === 'terrain') this.view.terrain(m)
      if (m.type === 'frame') {
        this.view.frame(m)
        this.view.game.effects.length = 0
      }
    },
    controls() {
      this.view.update(1 / 15)
      const g = this.view.game,
        p = g.player
      if (!p.hp) {
        drive.stop()
        target = 0
        limit = g.elapsed + 7
        return
      }
      let next = orders[target % orders.length]
      if (dist(p, next) < 3.5 || g.elapsed > limit || (!drive.route.length && !drive.go(g, next))) {
        target++
        limit = g.elapsed + 6
        drive.stop()
        next = orders[target % orders.length]
      }
      const rank = (u) =>
        dist(p, u) - (u.model === 'pak' ? 27 : u.model === 'squad' ? 12 : 0) - (u.warning ? 12 : 0)
      const seen = g.enemies
        .filter((u) => u.hp && u.spotted && dist(u, p) < sight)
        .sort((a, b) => rank(a) - rank(b))
      const aim = seen.find((u) => !g.cover(u, true)) ?? seen.find((u) => soft(g.cover(u)))
      return {
        type: 'input',
        input: {
          throttle: 0,
          steer: 0,
          drive: drive.update(g, 1 / 15),
          fire: !!aim,
          high: !!aim && (g.cover(aim)?.kind === 'wall' || aim.model === 'panther'),
          target: aim ?? next,
          ammo: aim && ['squad', 'pak'].includes(aim.model) ? 'HE' : 'AP',
        },
      }
    },
  }
}

for (const size of [2, 4])
  test(size + ' independent co-op clients can clear the scaled patrol, regroup and replay', () => {
    const service = new Rooms()
    const team = Array.from({ length: size }, (_, i) => driver(i))
    const host = team[0]
    service.handle(host, { type: 'create', tank: 'jumbo', tactical: true, winter: size === 4 }, 0)
    for (const [index, d] of team.slice(1).entries())
      service.handle(d, { type: 'join', code: host.code, tank: ['sherman', 'stuart', 'jumbo'][index] }, 0)
    service.handle(host, { type: 'start' }, 0)
    let now = 0
    for (let tick = 0; tick < 15 * 220; tick++) {
      for (const d of team) {
        const order = d.controls()
        if (order) service.handle(d, order, now)
      }
      service.tick((now += 1000 / 30))
      service.tick((now += 1000 / 30))
      if (['victory', 'defeat'].includes(host.view.game.status)) break
    }
    for (const player of team) {
      const g = player.view.game
      assert.equal(g.status, 'victory', 'Patrol after ' + g.elapsed + 's with ' + g.kills + ' kills')
      assert.equal(g.kills, 8 + (size - 1) * 2)
      assert.equal(g.elapsed, host.view.game.elapsed)
      assert.ok(g.fired > 0)
    }
    service.handle(host, { type: 'lobby' }, now)
    for (const d of team) assert.equal(d.room.inBattle, false)
    service.handle(host, { type: 'start' }, now)
    for (const d of team) {
      assert.equal(d.view.game.kills, 0)
      assert.equal(d.view.game.status, 'ready')
      assert.equal(d.room.round, 2)
    }
  })
