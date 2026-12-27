// Exercise the standalone game server from a directory with no node_modules.
import { spawn } from 'node:child_process'
import { once } from 'node:events'
import { createServer } from 'node:net'
import { mkdtemp, rm, copyFile } from 'node:fs/promises'
import { tmpdir } from 'node:os'
import { resolve, join } from 'node:path'
import assert from 'node:assert/strict'
import { WebSocket } from 'ws'
const dir = await mkdtemp(join(tmpdir(), 'patrol-'))
const socket = createServer()
socket.listen(0, '127.0.0.1')
await once(socket, 'listening')
const port = socket.address().port
socket.close()
await once(socket, 'close')
const base = 'http://127.0.0.1:' + port
const origin = 'https://tanks.sterkowitz.com'
let child
try {
  for (const file of ['server.cjs', 'index.html', 'index.html.gz'])
    await copyFile(resolve('dist', file), join(dir, file))
  child = spawn(process.execPath, ['server.cjs'], {
    cwd: dir,
    env: { ...process.env, PORT: String(port), PUBLIC_ORIGIN: origin, NODE_ENV: 'production' },
    stdio: ['ignore', 'pipe', 'inherit'],
  })
  const signal = AbortSignal.timeout(12000)
  await once(child.stdout, 'data', { signal })
  const res = await fetch(base + '/healthz', { signal })
  const status = await res.json()
  assert.equal(status.ok, true)
  assert.equal(status.windows, 7)
  assert.equal(status.ambush, 3)
  const installer = await fetch(base + '/download', { signal })
  assert.equal(installer.status, 200)
  const page = await installer.text()
  assert.ok(
    page.includes(
      'https://github.com/andysterks/ww2-tank/releases/latest/download/ForestPatrol-Launcher.exe'
    )
  )
  assert.ok(page.includes('data:font/woff2;base64,'))
  assert.match(page, /Smart App Control/)
  assert.match(page, /href="\/privacy"/)
  const privacy = await fetch(base + '/privacy', { signal })
  assert.equal(privacy.status, 200)
  assert.match(privacy.headers.get('content-type'), /^text\/html/)
  assert.match(privacy.headers.get('content-security-policy'), /default-src 'none'/)
  assert.match(await privacy.text(), /Windows game privacy/)
  const photo = await fetch(base + '/download/forest-patrol.jpg', { signal })
  assert.equal(photo.headers.get('content-type'), 'image/jpeg')
  assert.ok((await photo.arrayBuffer()).byteLength > 10000)
  assert.equal(status.revision, process.env.GITHUB_SHA || 'development')
  const web = await fetch(base + '/', { signal })
  assert.equal(web.headers.get('content-encoding'), 'gzip')
  assert.match(await web.text(), /Forest Patrol/)
  const ws = new WebSocket(base.replace('http', 'ws') + '/ws', { origin })
  await once(ws, 'open', { signal })
  ws.send(JSON.stringify({ type: 'create', tank: 'sherman', version: status.protocol }))
  const [message] = await once(ws, 'message', { signal })
  assert.equal(JSON.parse(message).type, 'welcome')
  ws.close()
  await once(ws, 'close', { signal })
  console.log('Standalone release passed HTTP and WebSocket checks.')
} finally {
  if (child && child.exitCode === null) {
    child.kill()
    await once(child, 'exit')
  }
  await rm(dir, { recursive: true, force: true })
}
