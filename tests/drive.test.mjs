import test from 'node:test'
import assert from 'node:assert/strict'
import { Battle, unit } from '../src/sim.ts'
import {
  stickHeading,
  stickStrength,
  TouchDrive,
  driveStep,
  trackStep,
  transmission,
} from '../src/drive.ts'
import { roster, delta, dist, offset, specs } from '../src/data.ts'

test('joystick follows screen direction for different view angles', () => {
  for (const yaw of [0, 0.34, 0.58, -2.5, 5]) {
    for (const pitch of [0.49, 0.71, 1.4]) {
      for (const [x, y] of [
        [0, -1],
        [1, 0],
        [0, 1],
        [-1, 0],
        [1, -1],
        [-0.25, 0.78],
      ]) {
        const effective = stickHeading(x, y, yaw, pitch) + yaw
        const projected = Math.atan2(Math.sin(effective), Math.cos(effective) * Math.sin(pitch))
        assert.ok(Math.abs(delta(projected, Math.atan2(x, -y))) < 0.0001)
      }
    }
  }
})
test('center dead zone and fine control', () => {
  assert.equal(stickStrength(7, 60), 0)
  assert.ok(stickStrength(20, 60) < 0.25)
  assert.equal(stickStrength(90, 60), 1)
})
for (const model of roster) {
  test(model + ' must brake before changing gear, then takes several seconds to reach patrol speed', () => {
    const player = unit(model, 0, 0, 0)
    const drive = new TouchDrive()
    drive.manual(Math.PI, 1)
    for (let i = 0; i < 60; i++) driveStep(player, drive.update({ player }, 1 / 60), 1 / 60)
    assert.ok(player.speed < 0)
    assert.ok(Math.abs(player.yaw) < 0.01)
    assert.ok(-player.speed <= transmission[model].reverse)
    drive.manual(0, 1)
    let stopped = false
    for (let i = 0; i < 60; i++) {
      driveStep(player, drive.update({ player }, 1 / 60), 1 / 60)
      if (!player.speed) stopped = true
    }
    assert.ok(stopped && player.speed > 0 && player.speed < specs[model].speed * 0.33)
    for (let i = 0; i < 300; i++) driveStep(player, drive.update({ player }, 1 / 60), 1 / 60)
    assert.equal(player.speed, specs[model].speed)
    drive.stop()
    let coast = 0
    for (let i = 0; i < 120; i++) {
      const order = drive.update({ player }, 1 / 60)
      if (!order) break
      driveStep(player, order, 1 / 60)
      coast += player.speed / 60
    }
    assert.ok(coast > 3 && coast < 7)
    assert.equal(player.speed, 0)
  })
  test(model + ' uses the same drivetrain on keys, stick and steering assist', () => {
    const straight = unit(model, 0, 0, 0)
    const stick = unit(model, 0, 0, 0)
    for (let i = 0; i < 300; i++) {
      trackStep(straight, 1, 0, 1 / 60)
      driveStep(stick, { heading: 0, reverse: false, strength: 1, precision: false }, 1 / 60)
      assert.equal(straight.speed, stick.speed)
      if (i === 59) assert.ok(stick.speed < specs[model].speed * 0.4)
    }
    const turn = unit(model, 0, 0, 0)
    for (let i = 0; i < 60; i++) {
      trackStep(straight, 1, 1, 1 / 60)
      trackStep(turn, 0, 1, 1 / 60)
      driveStep(stick, { heading: Math.PI / 2, strength: 1, precision: false, reverse: false }, 1 / 60)
    }
    assert.ok(turn.yaw < 0.85 && turn.yaw > 0.35)
    assert.ok(stick.yaw < turn.yaw && straight.yaw < turn.yaw * 0.78)
    assert.ok(straight.speed < specs[model].speed * 0.7)
  })
  test(model + ' drives around cover to an intersection, then stops', () => {
    const g = new Battle(model)
    g.enemies = []
    const drive = new TouchDrive(),
      goal = { x: -20, z: 5 }
    assert.ok(drive.go(g, goal))
    assert.ok(drive.route.length >= 2)
    for (let i = 0; i < 30 * 30; i++) {
      const order = drive.update(g, 1 / 30)
      if (!order) break
      for (let j = 0; j < 3; j++)
        g.step(1 / 90, {
          drive: order,
          throttle: 0,
          steer: 0,
          target: offset(g.player, g.player.yaw, 10),
          high: false,
          fire: false,
        })
    }
    assert.equal(g.player.speed, 0)
    assert.ok(dist(g.player, goal) < 0.4)
    assert.equal(drive.route.length, 0)
  })
}
