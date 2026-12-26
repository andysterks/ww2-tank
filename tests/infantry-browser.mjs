// Exercise actual taps and clicks on a controlled range. Expose the running
// game to this test server only. No debug API is included in release builds.
import { chromium } from 'playwright-core'
import { createServer } from 'vite'
import { strict as assert } from 'node:assert'
import { mkdir } from 'node:fs/promises'

const capture = process.argv.includes('--capture')
if (capture) await mkdir('scratch', { recursive: true })
const vite = await createServer({
  logLevel: 'error',
  server: { host: '127.0.0.1', port: 0, hmr: false, watch: null },
  plugins: [
    {
      name: 'test-range',
      enforce: 'pre',
      transform(code, id) {
        if (id.endsWith('/src/main.ts')) return code + '\nexport {view, game}'
      },
    },
  ],
})
await vite.listen()
const browser = await chromium.launch({
  channel: process.env.BROWSER_CHANNEL || 'chrome',
  headless: true,
  args: ['--enable-unsafe-swiftshader'],
})
const errors = []
try {
  for (const [width, height, mode] of [
    [1280, 780, 'direct'],
    [390, 844, 'direct'],
    [911, 820, 'gap'],
    [844, 390, 'blast'],
    [820, 911, 'queued'],
  ]) {
    const mobile = width < 1200
    const page = await browser.newPage({ hasTouch: mobile, isMobile: mobile, viewport: { width, height } })
    page.setDefaultTimeout(process.env.GITHUB_ACTIONS ? 60000 : 25000)
    page.on('pageerror', (e) => errors.push(e.message))
    page.on('console', (e) => {
      if (e.type() === 'error') errors.push(e.text())
    })
    await page.goto(vite.resolvedUrls.local[0])
    await page.waitForSelector('#tank')
    const aim = await page.evaluate(async (mode) => {
      const { view, game } = await import('/src/main.ts')
      window.testBattle = game
      const { soldierPosition, torsoHeight } = await import('/src/infantry.ts')
      const u = game.enemies[1]
      for (const e of game.enemies) {
        e.x = 50
        e.z = -50
        e.spotted = false
      }
      Object.assign(u, { x: 0, z: 34, gun: Math.PI, yaw: Math.PI })
      if (mode === 'queued') game.player.reload = 2
      if (mode === 'blast') {
        const bush = {
          x: 0,
          z: 37,
          kind: 'bush',
          radius: 0.9,
          scale: 0.81,
          variant: 0,
          yaw: 0,
          broken: false,
        }
        game.props.items.push(bush)
        game.props.index(bush)
      }
      Object.assign(game.player, { hp: 55, repair: 16, trackSide: 1 })
      game.player.faults.track = 4.4
      game.scan()
      view.rig.zoom = 28
      view.ready = false
      view.update(game, 0)
      const aimAt = mode === 'direct' ? soldierPosition(u, 0) : u
      return view.project(aimAt, torsoHeight(u.squad))
    }, mode)
    assert.ok(aim.on)
    await page.waitForSelector('#hull-work:visible')
    await page.waitForSelector('#faults:visible')
    if (mode === 'blast' || mode === 'queued') await page.locator('#HE').tap()
    if (!mobile) {
      await page.mouse.move(aim.x, aim.y)
      await page.waitForSelector('#HE.recommended')
      assert.equal(await page.innerText('#blocked'), 'USE HE')
    }
    if (capture) await page.screenshot({ path: 'scratch/infantry-' + width + '.png' })
    if (mobile) await page.touchscreen.tap(aim.x, aim.y)
    else await page.mouse.click(aim.x, aim.y)
    if (mode === 'queued') {
      await page.waitForFunction(() => window.testBattle.elapsed > 0.1)
      await page.evaluate(() => {
        const g = window.testBattle
        // The squad leaves view well before reloading completes.
        g.enemies[1].x = 42
        g.scan()
      })
      await page.waitForFunction(() => window.testBattle.craters.length > 0)
      const impact = await page.evaluate(() => window.testBattle.craters.at(-1))
      assert.ok(Math.hypot(impact.x, impact.z - 34) < 0.2)
    }
    await page.waitForFunction(() => window.testBattle.fired === 1 && window.testBattle.elapsed > 0.54)
    const result = await page.evaluate(async () => {
      const { game } = await import('/src/main.ts')
      const u = game.enemies[1]
      return {
        hits: game.hits,
        kills: game.kills,
        remaining: u.squad.members,
        cover: game.props.items.at(-1).broken,
        repair: game.repair,
      }
    })
    assert.equal(result.hits, mode === 'gap' || mode === 'queued' ? 0 : 1)
    assert.equal(result.kills, mode === 'blast' ? 1 : 0)
    assert.equal(result.remaining, mode === 'blast' ? 0 : mode === 'direct' ? 2 : 3)
    assert.ok(result.repair > 16)
    if (mode === 'blast') assert.ok(result.cover)
    if (mode === 'direct') await page.waitForSelector('.enemy.pinned:visible')
    if (capture) await page.screenshot({ path: 'scratch/infantry-' + width + '-after.png' })
    console.log(width + ' × ' + height, mode, 'passed')
    await page.close()
  }
  assert.deepEqual(errors, [])
} finally {
  await browser.close()
  await vite.close()
}
