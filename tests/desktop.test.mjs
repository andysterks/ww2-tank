import assert from 'node:assert/strict'
import { after, before, test } from 'node:test'
import { once } from 'node:events'
import { mkdtemp, readFile, rm, writeFile } from 'node:fs/promises'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { gzipSync } from 'node:zlib'
import { WebSocket } from 'ws'
import { createApp } from '../server/app.ts'

let app, base, root, page
let connections = 0
before(async () => {
  root = await mkdtemp(join(tmpdir(), 'patrol-desktop-'))
  page = await readFile('server/download.html', 'utf8')
  await writeFile(join(root, 'index.html'), page)
  await writeFile(join(root, 'index.html.gz'), gzipSync(page))
  app = createApp({
    root,
    revision: 'desktop-test',
    hosted: {
      version: 7,
      layout: 0,
      accept(ws) {
        connections++
        ws.close(1000)
      },
      close() {},
    },
    download: {
      image: await readFile('server/forest-patrol.jpg'),
      privacy: await readFile('server/privacy.html'),
    },
  })
  app.server.listen(0, '127.0.0.1')
  await once(app.server, 'listening')
  base = 'http://127.0.0.1:' + app.server.address().port
})
after(async () => {
  app?.close()
  if (root) await rm(root, { recursive: true, force: true })
})
test('old entry points and friend links land on the same Windows installer', async () => {
  for (const path of ['/', '/index.html', '/download', '/download/', '/?join=old']) {
    const response = await fetch(base + path)
    assert.equal(response.status, 200)
    assert.match(response.headers.get('content-security-policy'), /default-src 'none'/)
    assert.equal(response.headers.get('cache-control'), 'no-cache')
    assert.equal(await response.text(), page)
  }
  assert.match(page, /releases\/latest\/download\/ForestPatrol-Launcher\.exe/)
  assert.match(page, /Forest Patrol/)
  assert.match(page, /Ambush/)
  assert.match(page, /Join crew/)
  assert.doesNotMatch(page, /<script|<canvas|browser game|practice range|First Contact/i)
})
test('Windows download supports HEAD and distinct compressed cache entries', async () => {
  const raw = await fetch(base, { method: 'HEAD', headers: { 'accept-encoding': 'gzip;q=0, identity' } })
  assert.equal(raw.headers.get('content-encoding'), null)
  assert.equal(Number(raw.headers.get('content-length')), Buffer.byteLength(page))
  assert.equal(await raw.text(), '')
  const packed = await fetch(base + '/download', { headers: { 'accept-encoding': 'gzip' } })
  assert.equal(packed.headers.get('content-encoding'), 'gzip')
  assert.equal(packed.headers.get('vary'), 'Accept-Encoding')
  assert.notEqual(packed.headers.get('etag'), raw.headers.get('etag'))
  assert.equal(await packed.text(), page)
  const same = await fetch(base, {
    headers: { 'if-none-match': packed.headers.get('etag'), 'accept-encoding': 'gzip' },
  })
  assert.equal(same.status, 304)
})
test('the privacy and support links stay public, and only desktop modes appear in health', async () => {
  assert.deepEqual(await (await fetch(base + '/healthz')).json(), {
    ok: true,
    platform: 'windows',
    revision: 'desktop-test',
    windows: 7,
    ambush: 4,
  })
  assert.match(page, /github\.com\/andysterks\/ww2-tank\/issues/)
  const privacy = await fetch(base + '/privacy')
  assert.match(await privacy.text(), /Windows game privacy/)
  const photo = await fetch(base + '/download/forest-patrol.jpg')
  assert.equal(photo.headers.get('content-type'), 'image/jpeg')
  await photo.arrayBuffer()
  for (const path of [
    '/ws',
    '/src/main.ts',
    '/assets/soundbank.wav',
    '/practice',
    '/admin',
    '/server.cjs',
  ]) {
    assert.equal((await fetch(base + path)).status, 404)
  }
  assert.equal((await fetch(base, { method: 'POST' })).status, 405)
})
test('only the desktop route with a Windows handshake can start a session', async () => {
  const wsURL = base.replace('http:', 'ws:')
  const windows = { headers: { 'X-Forest-Patrol': 'windows' } }
  for (const [path, options] of [
    ['/ws', { origin: base }],
    ['/ws', windows],
    ['/patrol', { origin: base }],
    ['/patrol?practice=1', windows],
  ]) {
    const peer = new WebSocket(wsURL + path, options)
    const [failure] = await once(peer, 'error')
    assert.match(failure.message, /403/)
  }
  assert.equal(connections, 0)
  const peer = new WebSocket(wsURL + '/patrol', windows)
  const [status] = await once(peer, 'close')
  assert.equal(status, 1000)
  assert.equal(connections, 1)
})
