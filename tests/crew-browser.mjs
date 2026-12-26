import { strict as assert } from 'node:assert'
import { open, snap, fits, errors, origin, close, checkInvite } from './online-browser.mjs'

const clients = []
const roles = ['driver', 'gunner', 'commander']
const trace = []
const views = ['first', 'overhead']
const station = (p, role, view = 'first') =>
  p.waitForSelector(
    '#hud.online.crew' + (view === 'first' ? '.first' : ':not(.first)') + '[data-station=' + role + ']'
  )
const waitAll = (selector) => Promise.all(clients.map((p) => p.waitForSelector(selector)))
const screenshot = (p, name) => snap(p, 'crew-' + name)
const viewButton = (view) => '[data-view="' + view + '"]'
const pressed = (view) => viewButton(view) + '[aria-pressed=true]'
const seat = (role) => '.crew-seat[data-role=' + role + ']'
async function selectView(p, view) {
  await p.locator(viewButton(view)).tap()
  await waitAll(pressed(view))
  for (const other of clients.slice(1))
    for (const v of views) assert.ok(await other.isDisabled(viewButton(v)))
}
async function start(p, view, order) {
  await p.locator('#start-patrol').tap()
  for (const [i, page] of clients.entries()) {
    await station(page, order[i], view)
    await page.waitForSelector('#score:has-text("0 / 8")')
    assert.equal(await page.isVisible('#armament'), order[i] === 'gunner')
    assert.equal(await page.isVisible('#glass'), view === 'first')
    assert.equal(await page.locator('#squad-markers .friend').count(), 0)
  }
}
async function touchDrive(p) {
  const s = await p.context().newCDPSession(p)
  const stick = await p.locator('#stick').boundingBox()
  const x = stick.x + stick.width / 2,
    y = stick.y + stick.height / 2
  await s.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y }] })
  await s.send('Input.dispatchTouchEvent', { type: 'touchMove', touchPoints: [{ x, y: y - 38 }] })
  try {
    await p.waitForFunction(() => +document.getElementById('speed').textContent > 3)
  } finally {
    await s.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] })
    await s.detach()
  }
  await p.waitForFunction(() => document.getElementById('speed').textContent === '0')
}
async function glanceAndCenter(p) {
  // Touch Center immediately after a fast swipe. The browser can discard
  // this click if it treats the previous gesture as scrolling.
  const session = await p.context().newCDPSession(p)
  const { width, height } = p.viewportSize()
  const x = width / 2,
    y = height / 2
  const center = await p.locator('#center-sight').boundingBox()
  const touch = (type, points) => session.send('Input.dispatchTouchEvent', { type, touchPoints: points })
  try {
    await touch('touchStart', [{ x, y }])
    for (let i = 1; i <= 6; i++) await touch('touchMove', [{ x: x + 20 * i, y }])
    await p.waitForFunction(() => parseInt(document.getElementById('crew-heading').textContent, 10) > 15)
    await touch('touchEnd', [])
    await touch('touchStart', [{ x: center.x + center.width / 2, y: center.y + center.height / 2 }])
    await touch('touchEnd', [])
    await p.waitForSelector('#crew-heading:has-text("000°")')
  } finally {
    await session.detach()
  }
}
async function turn(p) {
  await p.keyboard.down('ArrowRight')
  try {
    await p.waitForFunction(() => parseInt(document.getElementById('crew-heading').textContent, 10) >= 5)
  } finally {
    await p.keyboard.up('ArrowRight')
  }
}
async function regroup(p) {
  await p.locator('#station-chooser').tap()
  await p.locator('#regroup-live').tap()
  await p.locator('#regroup-live[data-confirm=yes]').tap()
  await waitAll('.co-crew')
}
try {
  const a = await open(
    true,
    origin,
    (f) => trace.push({ allies: f.allies, kills: f.kills, crew: f.crew }),
    { width: 911, height: 820 }
  )
  clients.push(a)
  await a.locator('#coop').tap()
  await a.locator('#mode-crew').tap()
  await a.locator('#callsign').fill('Eagle')
  await a.locator('#create-room').tap()
  await a.waitForSelector('#start-patrol:enabled:has-text("practice")')
  const code = await a.innerText('#invite-code')
  const url = origin + '/#room=' + code + '&crew=1'
  assert.equal(a.url(), url)
  await checkInvite(a, url)
  await a.locator('[data-setting="Relaxed"]').tap()
  await a.waitForSelector('[data-setting="Relaxed"][aria-pressed=true]')
  await a.waitForSelector(pressed('first'))
  const b = await open(false, url)
  clients.push(b)
  await b.waitForSelector('#heading:has-text("Join the crew")')
  assert.equal(await b.inputValue('#room-code'), code)
  await b.locator('#callsign').fill('Fox')
  await b.locator('#join-room').click()
  await b.waitForSelector(seat('gunner') + '[aria-pressed=true]')
  const c = await open(true, origin + '/#crew', undefined, { width: 844, height: 390 })
  clients.push(c)
  await c.waitForSelector('#mode-crew[aria-pressed=true]')
  await c.locator('#callsign').fill('Scout')
  await c.locator('#room-code').fill(code.toLowerCase())
  await c.locator('#join-room').tap()
  await waitAll('#crew-count:has-text("3 / 3")')
  for (const [i, p] of clients.entries()) {
    await p.waitForSelector(seat(roles[i]) + '[aria-pressed=true]')
    await fits(p)
  }
  await screenshot(a, 'lobby')
  await screenshot(c, 'lobby-landscape')
  await selectView(a, 'overhead')
  await selectView(a, 'first')
  console.log('All three crew members joined by QR link or code. Only the host controls the camera.')
  await start(a, 'first', roles)
  await glanceAndCenter(a)
  assert.ok(trace.every((f) => !f.allies[0].speed && !f.allies[0].yaw && !f.allies[0].gun))
  await c.waitForSelector('#crew-contact:has-text("Luchs")')
  await b.waitForSelector('#crew-contact:has-text("On target")')
  await a.keyboard.press('Space')
  await b.locator('#HE').click()
  await waitAll('#HE.selected:visible, #crew-ammo:visible:has-text("HE")')
  await b.keyboard.press('1')
  await waitAll('#AP.selected:visible, #crew-ammo:visible:has-text("AP")')
  assert.ok(trace.length > 0 && trace.every((f) => !f.allies[0].fired))
  await c.locator('#zoom-sight').tap()
  await c.waitForSelector('#magnification:has-text("3×")')
  await turn(c)
  assert.equal(await b.innerText('#crew-heading'), '000°')
  await c.locator('#center-sight').tap()
  await c.waitForSelector('#crew-heading:has-text("000°")')
  await c.waitForSelector('#crew-contact:has-text("Luchs")')
  await b.keyboard.press('z')
  await b.waitForSelector('#magnification:has-text("2×")')
  await screenshot(a, 'driver')
  await screenshot(b, 'gunner')
  await screenshot(c, 'commander')
  await turn(b)
  await c.locator('#mark-target').tap()
  await waitAll('#crew-nav:has-text("Luchs")')
  await b.locator('#follow-mark').click()
  await b.waitForSelector('#crew-heading:has-text("000°")')
  await b.waitForSelector('#crew-traverse', { state: 'hidden' })
  await b.waitForSelector('#crew-contact:has-text("On target")')
  await screenshot(b, 'gunner-mark')
  assert.ok(!trace.at(-1).allies[0].fired)
  await b.keyboard.press('Space')
  await waitAll('#score:has-text("1 / 8")')
  assert.ok(trace.some((f) => f.kills === 1 && f.allies[0].fired === 1 && f.crew.view === 'first'))
  console.log('Independent optics, shared ammo, marker, turret traverse and a single aimed AP hit passed.')
  await touchDrive(a)
  assert.ok(trace.some((f) => f.allies[0].speed > 0.8))
  await b.reload()
  await station(b, 'gunner')
  await b.waitForSelector('#score:has-text("1 / 8")')
  await a.locator('#station-chooser').tap()
  await a.locator(seat('commander')).tap()
  await c.locator('#swap-review').tap()
  await c.locator(seat('driver')).tap()
  await station(a, 'commander')
  await station(c, 'driver')
  await a.waitForSelector('#modal', { state: 'hidden' })
  await c.waitForSelector('#modal', { state: 'hidden' })
  await c.locator('#crew-map').tap()
  await c.waitForSelector('#largeMap')
  await c.locator('#close').tap()
  console.log('Touch driving, reconnect, consent-based seat exchange and tactical map passed.')
  await regroup(a)
  await selectView(a, 'overhead')
  await start(a, 'overhead', ['commander', 'gunner', 'driver'])
  const label = await a.waitForSelector('#markers .enemy:visible')
  const r = await label.boundingBox()
  await a.touchscreen.tap(r.x + r.width / 2, r.y + r.height / 2)
  await waitAll('#crew-nav:has-text("Luchs")')
  await screenshot(a, 'overhead')
  await b.keyboard.press('g')
  await b.keyboard.press('Space')
  await waitAll('#score:has-text("1 / 8")')
  assert.ok(trace.some((f) => f.kills === 1 && f.crew.view === 'overhead'))
  assert.ok(trace.every((f) => f.crew && f.allies.length === 1))
  console.log('The same crew returned to the lobby, changed to overhead and cleared the first contact.')
  await regroup(a)
  for (const p of [b, c]) {
    await p.locator('#leave-room').click()
    await p.waitForSelector('#hud:not(.online):not(.crew)')
    clients.splice(clients.indexOf(p), 1)
    await p.close()
  }
  await a.waitForSelector('#start-patrol:has-text("practice")')
  await selectView(a, 'first')
  await a.locator('#start-patrol').tap()
  await station(a, 'commander')
  await a.keyboard.press('3')
  await station(a, 'driver')
  await a.keyboard.press('4')
  await station(a, 'gunner')
  await a.locator('#mark-target').tap()
  await a.waitForSelector('#crew-nav:has-text("Luchs")')
  await a.locator('#fire-gun').tap()
  await a.waitForSelector('#score:has-text("1 / 8")')
  await a.locator('#station-chooser').tap()
  // Sample in the exit event to catch stale scores even on fast renderers.
  await a.evaluate(() => {
    window.addEventListener(
      'click',
      () => {
        window.scoreAtExit = document.getElementById('score').textContent
      },
      { once: true }
    )
  })
  await a.locator('#leave-room').tap()
  await a.waitForSelector('#hud:not(.online):not(.crew)')
  assert.equal(await a.evaluate(() => window.scoreAtExit), '0 / 8')
  assert.equal(await a.innerText('#score'), '0 / 8')
  assert.equal(await a.isVisible('#glass'), false)
  assert.deepEqual(errors, [])
  console.log('Solo practice, mobile mark and fire, and restoration of solo play passed on ' + origin)
} catch (e) {
  console.log('Page errors', errors, 'Total frames', trace.length)
  for (const [i, p] of clients.entries()) {
    console.log((await p.locator('body').innerText()).slice(-800))
    await screenshot(p, 'failed-' + roles[i])
  }
  throw e
} finally {
  await close()
}
