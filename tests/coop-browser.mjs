import { strict as assert } from 'node:assert'
import {
  open as openPage,
  snap as screenshot,
  fits,
  errors,
  origin,
  close,
  checkInvite,
} from './online-browser.mjs'

const trace = []
const snap = (p, name) => screenshot(p, 'coop-' + name)
const open = (mobile, url) =>
  openPage(mobile, url, (f) => trace.push({ mobile, kills: f.kills, tanks: f.allies, elapsed: f.elapsed }))
let a, b
try {
  a = await open(false, origin)
  await snap(a, 'home')
  await a.locator('#coop').click()
  await snap(a, 'entry')
  await a.locator('#callsign').fill('Eagle')
  await a.locator('#create-room').click()
  await a.waitForSelector('#start-patrol:disabled')
  const code = await a.innerText('#invite-code')
  const url = origin + '/#room=' + code
  assert.equal(a.url(), url)
  await checkInvite(a, url)
  await a.locator('[data-setting="Winter"]').click()
  await a.waitForSelector('[data-setting="Winter"][aria-pressed=true]')
  await a.locator('[data-setting="Relaxed"]').click()
  await a.waitForSelector('[data-setting="Relaxed"][aria-pressed=true]')
  await a.locator('[data-vehicle="jumbo"]').click()
  await a.waitForSelector('[data-vehicle="jumbo"][aria-pressed=true]')
  await snap(a, 'waiting')
  console.log('Room created, local QR decoding and host settings passed.')
  b = await open(true, url)
  assert.equal(await b.inputValue('#room-code'), code)
  await snap(b, 'invite')
  await b.locator('#callsign').fill('Fox')
  await b.locator('#join-room').tap()
  await b.waitForSelector('[data-setting="Winter"]:disabled[aria-pressed=true]')
  await b.locator('[data-vehicle="stuart"]').tap()
  await b.waitForSelector('[data-vehicle="stuart"][aria-pressed=true]')
  await a.waitForSelector('#start-patrol:enabled')
  assert.match(await a.innerText('.co-roster'), /Fox/)
  await snap(a, 'lobby')
  await fits(a)
  for (const [width, height] of [
    [390, 844],
    [844, 390],
    [911, 820],
    [820, 911],
    [375, 667],
  ]) {
    await b.setViewportSize({ width, height })
    await snap(b, 'lobby-' + width)
    await fits(b)
  }
  console.log('Two separate browser sessions joined. Tank choice and lobby layouts passed.')
  await b.setViewportSize({ width: 911, height: 820 })
  await a.locator('#start-patrol').click()
  for (const p of [a, b]) {
    await p.waitForSelector('#hud.online')
    await p.waitForSelector('.friend:visible')
    assert.equal(await p.innerText('#score'), '0 / 10')
  }
  assert.equal(await a.innerText('#model'), 'SHERMAN JUMBO')
  assert.equal(await b.innerText('#model'), 'M5A1 STUART')
  await snap(a, 'battle')
  await snap(b, 'touch')
  await b.locator('#shoot').tap()
  for (const p of [a, b])
    await p.waitForFunction(() => document.getElementById('score').textContent === '1 / 10')
  assert.ok(trace.some((f) => f.mobile && f.tanks[1].fired === 1 && !f.tanks[0].fired))
  // The game intentionally clears input when a browser loses focus. Finish
  // returning from the guest's touchscreen before holding a key on the host.
  await a.bringToFront()
  await a.waitForFunction(() => !document.hidden && document.hasFocus())
  await a.keyboard.down('w')
  try {
    await a.waitForFunction(() => +document.getElementById('speed').textContent > 8, undefined, {
      polling: 50,
    })
  } finally {
    await a.keyboard.up('w')
  }
  await b.bringToFront()
  await b.locator('#HE').tap()
  await b.waitForSelector('#HE.selected')
  await a.waitForSelector('#AP.selected')
  await b.waitForFunction(() => document.getElementById('speed').textContent === '0')
  assert.ok(trace.some((f) => f.mobile && f.kills === 1 && f.tanks[0].speed > 0 && !f.tanks[1].speed))
  console.log('Both players received the kill and independent controls.')
  // An open platoon menu stops the host tank, but must not pause the guest.
  await a.keyboard.press('Escape')
  await a.waitForSelector('#leave-room')
  await snap(a, 'platoon')
  await b.reload()
  await b.waitForSelector('#hud.online')
  await b.waitForSelector('#score:has-text("1 / 10")')
  assert.equal(await b.innerText('#model'), 'M5A1 STUART')
  await b.locator('#map').tap()
  await b.waitForSelector('#largeMap')
  await snap(b, 'map')
  await b.locator('#close').tap()
  await b.touchscreen.tap(504, 298)
  await b.waitForSelector('#brake')
  // Capture the stop button on the first moving frame. The authoritative
  // simulation keeps moving while Playwright waits for layout stability.
  const stop = await b.waitForFunction(() => {
    const button = document.getElementById('brake')
    if (button.hidden || +document.getElementById('speed').textContent <= 3) return false
    const rect = button.getBoundingClientRect()
    return { x: rect.x + rect.width / 2, y: rect.y + rect.height / 2 }
  })
  const { x, y } = await stop.jsonValue()
  await b.touchscreen.tap(x, y)
  await b.waitForSelector('#brake', { state: 'hidden' })
  await b.waitForFunction(() => document.getElementById('speed').textContent === '0')
  console.log('Shared kill, independent controls, rejoin, map and mobile tap-to-drive passed.')
  await a.locator('#leave-room').click()
  await a.waitForSelector('#hud:not(.online)')
  assert.equal(await a.innerText('#score'), '0 / 8')
  await b.waitForSelector('#coop:has-text("1 / 4")')
  await b.locator('#coop').tap()
  await b.locator('#leave-room').tap()
  await b.waitForSelector('#hud:not(.online)')
  assert.equal(b.url(), origin + '/')
  await b.locator('#coop').tap()
  await b.locator('#room-code').fill(code.toLowerCase())
  await b.locator('#join-room').tap()
  await b.waitForSelector('#room-message:visible')
  assert.match(await b.innerText('#room-message'), /Room not found/)
  await b.locator('#close').tap()
  await b.waitForSelector('#modal[hidden]', { state: 'attached' })
  assert.deepEqual(errors, [])
  console.log('Leaving, closed room handling and return to solo passed on ' + origin)
} catch (e) {
  console.log('Page errors', errors)
  console.log('Received ' + trace.length + ' frames')
  console.log('Host peak km/h', trace.reduce((v, f) => Math.max(v, Math.abs(f.tanks[0]?.speed ?? 0) * 3.6), 0))
  for (const p of [a, b])
    if (p) {
      console.log((await p.locator('body').innerText()).slice(-700))
      await snap(p, p === a ? 'failed-host' : 'failed-guest')
    }
  throw e
} finally {
  await close()
}
