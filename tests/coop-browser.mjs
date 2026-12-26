import { chromium } from 'playwright-core'
import { strict as assert } from 'node:assert'
import { resolve } from 'node:path'
import { mkdir } from 'node:fs/promises'
import { once } from 'node:events'
import { PNG } from 'pngjs'
import jsQR from 'jsqr'
import { createApp } from '../server/app.ts'

const capture = process.argv.includes('--capture')
if (capture) await mkdir('scratch', { recursive: true })
const local = process.env.COOP_ORIGIN ? undefined : createApp({ root: resolve('dist') })
if (local) {
  local.server.listen(0, '127.0.0.1')
  await once(local.server, 'listening')
}
const origin = process.env.COOP_ORIGIN || 'http://127.0.0.1:' + local.server.address().port
const browser = await chromium.launch({
  channel: process.env.BROWSER_CHANNEL || 'chrome',
  headless: true,
  args: [
    '--enable-unsafe-swiftshader',
    '--disable-background-timer-throttling',
    '--disable-renderer-backgrounding',
  ],
})
const errors = []
const trace = []
async function open(mobile, url) {
  const p = await browser.newPage({
    deviceScaleFactor: process.env.GITHUB_ACTIONS ? 0.4 : 1,
    viewport: mobile ? { width: 390, height: 844 } : { width: 1280, height: 760 },
    hasTouch: mobile,
    isMobile: mobile,
  })
  // Two WebGL views share one CPU renderer on the hosted runner. Use the
  // phone graphics preset for both while retaining full CSS viewport sizes.
  if (process.env.GITHUB_ACTIONS)
    await p.addInitScript(() => localStorage.setItem('ardennes-graphics', 'smooth'))
  p.setDefaultTimeout(process.env.GITHUB_ACTIONS ? 60000 : 25000)
  p.on('pageerror', (e) => errors.push(e.message))
  p.on('console', (msg) => {
    if (msg.type() === 'error') errors.push(msg.text())
  })
  p.on('websocket', (socket) => {
    assert.equal(socket.url(), origin.replace(/^http/, 'ws') + '/ws')
    socket.on('framereceived', (msg) => {
      const f = JSON.parse(msg.payload)
      if (f.type === 'frame') trace.push({ mobile, kills: f.kills, tanks: f.allies, elapsed: f.elapsed })
    })
  })
  await p.goto(url)
  await p.waitForSelector('#tank')
  await p.evaluate(() => document.fonts.ready)
  return p
}
async function snap(p, name) {
  if (!capture) return
  await p.waitForTimeout(180)
  await p.screenshot({ path: 'scratch/coop-' + name + '.png' })
}
async function fits(p) {
  const s = await p
    .locator('#panel')
    .evaluate((el) => [el.clientWidth, el.scrollWidth, el.clientHeight, el.scrollHeight])
  assert.ok(s[1] <= s[0] + 1, 'Lobby overflows horizontally ' + s)
  assert.ok(s[3] <= s[2] + 1, 'Lobby requires scrolling ' + s)
}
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
  const qr = PNG.sync.read(
    Buffer.from(await a.locator('#invite-qr').evaluate((e) => e.toDataURL().split(',')[1]), 'base64')
  )
  assert.equal(jsQR(qr.data, qr.width, qr.height)?.data, url)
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
  await a.keyboard.down('w')
  await a.waitForFunction(() => +document.getElementById('speed').textContent > 8)
  await a.keyboard.up('w')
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
  for (const p of [a, b])
    if (p) {
      console.log((await p.locator('body').innerText()).slice(-700))
      await snap(p, p === a ? 'failed-host' : 'failed-guest')
    }
  throw e
} finally {
  await browser.close()
  local?.close()
}
