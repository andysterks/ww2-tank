import { chromium } from 'playwright-core'
import { strict as assert } from 'node:assert'
import { fileURLToPath } from 'node:url'
import { mkdir } from 'node:fs/promises'
const root = new URL('../dist/index.html', import.meta.url)
const browser = await chromium.launch({
  channel: process.env.BROWSER_CHANNEL || 'chrome',
  headless: true,
  args: ['--enable-unsafe-swiftshader'],
})
const issues = []
const capture = process.argv.includes('--capture')
if (capture) await mkdir('scratch', { recursive: true })
const shot = async (p, name) => {
  if (!capture) return
  await p.waitForTimeout(240)
  await p.screenshot({ path: 'scratch/' + name + '.png' })
}
async function page(mobile = false) {
  const p = await browser.newPage({
    deviceScaleFactor: process.env.GITHUB_ACTIONS ? 0.5 : 1,
    viewport: mobile ? { width: 844, height: 390 } : { width: 1440, height: 900 },
    isMobile: mobile,
    hasTouch: mobile,
  })
  p.on('pageerror', (e) => issues.push(e.message))
  p.on('request', (r) => {
    if (/^https?:/.test(r.url())) issues.push('Requested ' + r.url())
  })
  p.on('console', (msg) => {
    if (msg.type() === 'error') issues.push(msg.text())
  })
  p.setDefaultTimeout(process.env.GITHUB_ACTIONS ? 60000 : 25000)
  await p.addInitScript(() => {
    window.decoded = 0
    window.audioClips = []
    const start = AudioBufferSourceNode.prototype.start
    AudioBufferSourceNode.prototype.start = function (...args) {
      if (this.buffer) window.audioClips.push({ seconds: this.buffer.duration, loop: this.loop })
      return start.apply(this, args)
    }
    const decode = AudioContext.prototype.decodeAudioData
    AudioContext.prototype.decodeAudioData = function (...args) {
      const result = decode.apply(this, args)
      result.then(() => {
        window.decoded++
      })
      return result
    }
  })
  await p.goto(root.href)
  await p.waitForSelector('#tank')
  await p.evaluate(() => document.fonts.ready)
  await p.waitForTimeout(600)
  assert.equal(await p.innerText('#score'), '0 / 8')
  return p
}
try {
  const p = await page()
  await shot(p, 'desktop')
  const target = p.locator('.enemy').first()
  const at = await target.boundingBox()
  assert.ok(at)
  await p.mouse.click(at.x + at.width / 2, at.y + at.height + 92)
  await p.waitForFunction(() => document.getElementById('score').innerText === '1 / 8')
  await p.waitForFunction(() => window.decoded === 3)
  await p.waitForFunction(() => window.audioClips.filter((x) => x.loop).length >= 5)
  const channels = await p.evaluate(() => window.audioClips)
  assert.ok(
    channels.some((x) => x.loop && Math.abs(x.seconds - 3.94) < 0.01),
    'Sherman engine loop'
  )
  assert.ok(
    channels.some((x) => !x.loop && Math.abs(x.seconds - 1.38) < 0.01),
    'Reload mechanism'
  )
  assert.ok(
    channels.some((x) => !x.loop && Math.abs(x.seconds - 2) < 0.01),
    'Crew radio call'
  )
  await p.keyboard.press('2')
  await p.waitForSelector('#HE.selected')
  await p.locator('#AP').click()
  await p.waitForSelector('#AP.selected')
  await p.keyboard.down('w')
  await p.waitForFunction(() => +document.getElementById('speed').textContent >= 10)
  await p.keyboard.up('w')
  await p.keyboard.press('Escape')
  await p.waitForSelector('#tactical[aria-pressed=true]')
  await p.waitForSelector('#forest[aria-pressed=true]')
  await p.waitForSelector('#detail[aria-pressed=true]')
  await p.locator('#relaxed').click()
  await p.locator('#winter').click()
  await p.locator('#smooth').click()
  await p.waitForSelector('#winter[aria-pressed=true]')
  await p.waitForSelector('#relaxed[aria-pressed=true]')
  await p.waitForSelector('#smooth[aria-pressed=true]')
  await shot(p, 'pause-winter')
  await p.locator('#guide').click()
  await shot(p, 'field-manual')
  await p.keyboard.press('Escape')
  await p.locator('#resume').click()
  await shot(p, 'snow-patrol')
  await p.keyboard.press('v')
  await shot(p, 'tank-selection')
  await p.locator('[data-tank="jumbo"]').click()
  await p.waitForSelector('#tank:has-text("Sherman Jumbo")')
  await p.waitForTimeout(350)
  assert.equal(await p.innerText('#score'), '0 / 8')
  await p.keyboard.press('Escape')
  await p.waitForSelector('#relaxed[aria-pressed=true]')
  await p.waitForSelector('#winter[aria-pressed=true]')
  await p.locator('#detail').click()
  await p.locator('#forest').click()
  await p.locator('#tactical').click()
  await p.locator('#resume').click()
  const tape = () => p.locator('#tape').evaluate((e) => e.style.transform)
  const old = await tape()
  await p.mouse.move(705, 420)
  await p.mouse.down({ button: 'right' })
  await p.mouse.move(550, 620, { steps: 8 })
  await p.mouse.up({ button: 'right' })
  await p.mouse.wheel(0, -600)
  await p.waitForTimeout(300)
  assert.notEqual(old, await tape())
  await shot(p, 'orbit')
  await p.keyboard.press('c')
  await p.waitForTimeout(280)
  assert.equal(old, await tape())
  await p.keyboard.press('m')
  await p.waitForSelector('#largeMap')
  await p.keyboard.press('Escape')
  await p.keyboard.press('Space')
  await p.waitForFunction(() => document.getElementById('score').innerText === '1 / 8')
  await p.locator('#sound').click()
  assert.equal(await p.getAttribute('#sound', 'aria-pressed'), 'false')
  await p.locator('#sound').click()
  await p.close()
  const m = await page(true)
  await shot(m, 'landscape')
  await m.locator('#pause').tap()
  await m.waitForSelector('#smooth[aria-pressed=true]')
  await m.waitForSelector('#tactical[aria-pressed=true]')
  await m.locator('#winter').tap()
  await m.locator('#resume').tap()
  await shot(m, 'landscape-winter')
  await m.locator('#pause').tap()
  await m.locator('#forest').tap()
  await m.locator('#resume').tap()
  await m.locator('#tank').tap()
  await m.locator('[data-tank="stuart"]').tap()
  await m.waitForSelector('#tank:has-text("M5A1 Stuart")')
  await m.setViewportSize({ width: 390, height: 844 })
  await shot(m, 'portrait')
  for (const [width, height] of [
    [911, 820],
    [835, 752],
    [820, 911],
  ]) {
    await m.setViewportSize({ width, height })
    await m.waitForTimeout(450)
    const marker = await m.locator('.enemy').first().boundingBox()
    const map = await m.locator('#map').boundingBox()
    assert.ok(marker && marker.x + marker.width < map.x, 'Opening target must clear the minimap')
    await shot(m, 'fold-' + width)
  }
  await m.locator('#pause').tap()
  await m.locator('#winter').tap()
  await m.locator('#resume').tap()
  await shot(m, 'fold-winter')
  await m.locator('#pause').tap()
  await m.locator('#forest').tap()
  await m.locator('#resume').tap()
  await m.touchscreen.tap(460, 360)
  await m.waitForSelector('#brake')
  await m.waitForFunction(() => +document.getElementById('speed').textContent > 5)
  await shot(m, 'driving-tap')
  await m.locator('#shoot').tap()
  await m.waitForFunction(() => document.getElementById('score').innerText === '1 / 8')
  await m.waitForFunction(
    () => document.getElementById('brake').hidden && document.getElementById('speed').textContent === '0'
  )
  await m.touchscreen.tap(463, 255)
  await m.locator('#brake').tap()
  await m.waitForFunction(
    () => document.getElementById('brake').hidden && document.getElementById('speed').textContent === '0'
  )
  const stick = await m.locator('#stick').boundingBox()
  const x = stick.x + stick.width / 2,
    y = stick.y + stick.height / 2
  const session = await m.context().newCDPSession(m)
  for (const [type, dy] of [
    ['touchStart', 0],
    ['touchMove', -33],
  ]) {
    await session.send('Input.dispatchTouchEvent', { type, touchPoints: [{ x, y: y + dy }] })
  }
  await m.waitForFunction(() => +document.getElementById('speed').textContent > 5)
  await session.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] })
  await m.waitForFunction(() => document.getElementById('speed').textContent === '0')
  assert.deepEqual(issues, [])
  console.log('Passed offline desktop and touch browser checks for ' + fileURLToPath(root))
} finally {
  await browser.close()
}
