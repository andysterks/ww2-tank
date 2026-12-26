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
    '--disable-backgrounding-occluded-windows',
    '--disable-renderer-backgrounding',
  ],
})
const errors = []

async function open(mobile, url, onFrame, viewport) {
  const p = await browser.newPage({
    // SwiftShader renders several views on the runner's shared CPU. Preserve
    // every CSS pixel and UI control while reducing the 3D framebuffer cost.
    deviceScaleFactor: process.env.GITHUB_ACTIONS ? 0.28 : 1,
    viewport: viewport ?? (mobile ? { width: 390, height: 844 } : { width: 1280, height: 760 }),
    hasTouch: mobile,
    isMobile: mobile,
  })
  // Concurrent WebGL views share one CPU renderer on the hosted runner. Use the
  // phone graphics preset for all while retaining full CSS viewport sizes.
  if (process.env.GITHUB_ACTIONS)
    await p.addInitScript(() => localStorage.setItem('ardennes-graphics', 'smooth'))
  p.setDefaultTimeout(process.env.GITHUB_ACTIONS ? 90000 : 25000)
  p.on('pageerror', (e) => errors.push(e.message))
  p.on('console', (msg) => {
    if (msg.type() === 'error') errors.push(msg.text())
  })
  p.on('websocket', (socket) => {
    assert.equal(socket.url(), origin.replace(/^http/, 'ws') + '/ws')
    socket.on('framereceived', (msg) => {
      const f = JSON.parse(msg.payload)
      if (f.type === 'frame') onFrame?.(f)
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
  await p.screenshot({ path: 'scratch/' + name + '.png' })
}
async function fits(p) {
  const s = await p
    .locator('#panel')
    .evaluate((el) => [el.clientWidth, el.scrollWidth, el.clientHeight, el.scrollHeight])
  assert.ok(s[1] <= s[0] + 1, 'Lobby overflows horizontally ' + s)
  assert.ok(s[3] <= s[2] + 1, 'Lobby requires scrolling ' + s)
}
async function checkInvite(p, url) {
  const qr = PNG.sync.read(
    Buffer.from(await p.locator('#invite-qr').evaluate((e) => e.toDataURL().split(',')[1]), 'base64')
  )
  assert.equal(jsQR(qr.data, qr.width, qr.height)?.data, url)
}
async function close() {
  await browser.close()
  local?.close()
}
export { open, snap, fits, errors, origin, close, checkInvite }
