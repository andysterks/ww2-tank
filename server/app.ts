import { createServer } from 'node:http'
import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { WebSocketServer, WebSocket } from 'ws'
import { protocol } from '../src/protocol.ts'
import { Rooms, type Peer } from './rooms.ts'
import type { Hosted } from './hosted.ts'
import { maxClientBytes } from './authority/packets.ts'

interface Options {
  root?: string
  origin?: string
  revision?: string
  hosted?: Hosted
  download?: { page: Buffer; image: Buffer; privacy: Buffer }
}
export function createApp({ root, origin, hosted, download, revision = 'development' }: Options = {}) {
  const rooms = new Rooms()
  const html = root ? readFileSync(join(root, 'index.html')) : Buffer.from('Forest Patrol')
  const packed = root ? readFileSync(join(root, 'index.html.gz')) : undefined
  const health = JSON.stringify({
    ok: true,
    protocol,
    revision,
    windows: hosted?.version,
    ambush: hosted ? 3 : undefined,
  })
  const server = createServer({ requestTimeout: 10_000, headersTimeout: 8_000 }, (req, res) => {
    const url = req.url?.split('?')[0]
    res.setHeader('X-Content-Type-Options', 'nosniff')
    res.setHeader('Referrer-Policy', 'no-referrer')
    res.setHeader('X-Frame-Options', 'DENY')
    if (req.method !== 'GET' && req.method !== 'HEAD')
      return res.writeHead(405, { Allow: 'GET, HEAD' }).end()
    if (url === '/healthz')
      return res
        .writeHead(200, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store' })
        .end(health)
    if (
      download &&
      (url === '/download' ||
        url === '/download/' ||
        url === '/privacy' ||
        url === '/download/forest-patrol.jpg')
    ) {
      const image = url.endsWith('.jpg')
      const bytes = image ? download.image : url === '/privacy' ? download.privacy : download.page
      res.setHeader('Cache-Control', image ? 'public, max-age=3600' : 'no-cache')
      res.setHeader(
        'Content-Security-Policy',
        "default-src 'none'; style-src 'unsafe-inline'; img-src 'self' data:; font-src data:; base-uri 'none'; frame-ancestors 'none'"
      )
      res.writeHead(200, {
        'Content-Type': image ? 'image/jpeg' : 'text/html; charset=utf-8',
        'Content-Length': bytes.length,
      })
      return res.end(bytes)
    }
    if (url !== '/' && url !== '/index.html') return res.writeHead(404).end()
    const useGzip = packed && /\bgzip\b/.test(req.headers['accept-encoding'] ?? '')
    const bytes = useGzip ? packed : html
    if (useGzip) res.setHeader('Content-Encoding', 'gzip')
    res.setHeader('Vary', 'Accept-Encoding')
    res.setHeader('Cache-Control', 'no-cache')
    if (revision !== 'development') {
      const tag = '"' + revision + (useGzip ? '-gz' : '') + '"'
      res.setHeader('ETag', tag)
      if (req.headers['if-none-match'] === tag) return res.writeHead(304).end()
    }
    res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8', 'Content-Length': bytes.length })
    res.end(bytes)
  })

  const sockets = new WebSocketServer({ noServer: true, maxPayload: 1024, perMessageDeflate: false })
  const native = new WebSocketServer({
    noServer: true,
    maxPayload: maxClientBytes,
    perMessageDeflate: false,
  })
  const attempts = new Map<string, { count: number; until: number }>()
  server.on('upgrade', (req, socket, head) => {
    const address = origin
      ? String(req.headers['x-real-ip'] ?? req.socket.remoteAddress)
      : String(req.socket.remoteAddress)
    const trusted = origin
      ? req.headers.origin === origin
      : req.headers.origin === 'http://' + req.headers.host
    const fail = (status: string) => socket.end('HTTP/1.1 ' + status + '\r\nConnection: close\r\n\r\n')
    // Web clients still require the exact configured origin. Native clients
    // use a separate binary route and a header browser JS cannot add.
    const client = hosted && req.url === '/patrol' && req.headers['x-forest-patrol'] === 'windows'
    if (!client && (req.url !== '/ws' || !trusted)) return fail('403 Forbidden')
    const now = Date.now()
    let limit = attempts.get(address)
    if (!limit || limit.until < now) {
      limit = { count: 0, until: now + 60_000 }
      attempts.set(address, limit)
    }
    const route = client ? native : sockets
    if (++limit.count > 40 || route.clients.size >= (client ? 28 : 56)) return fail('429 Too Many Requests')
    route.handleUpgrade(req, socket, head, (ws) => route.emit('connection', ws, req))
  })
  const heartbeat = new WeakSet<WebSocket>()
  native.on('connection', (ws) => {
    ws.on('error', () => ws.terminate())
    ws.on('pong', () => heartbeat.delete(ws))
    hosted?.accept(ws)
  })
  sockets.on('connection', (ws) => {
    let closing = false
    const peer: Peer = {
      send(data) {
        if (ws.readyState !== WebSocket.OPEN) return
        if (ws.bufferedAmount > 256 * 1024) {
          ws.terminate()
          return
        }
        ws.send(data)
      },
      close() {
        closing = true
        ws.close(1000)
      },
    }
    const hello = setTimeout(() => {
      if (!peer.seat) ws.terminate()
    }, 10_000)
    ws.on('close', () => {
      clearTimeout(hello)
      rooms.disconnect(peer, Date.now())
    })
    ws.on('error', () => ws.terminate())
    ws.on('pong', () => heartbeat.delete(ws))
    let allowance = 64,
      previous = Date.now()
    ws.on('message', (raw, binary) => {
      if (closing) return
      const now = Date.now()
      allowance = Math.min(64, allowance + (now - previous) * 0.05)
      previous = now
      if (binary || --allowance < 0) return ws.terminate()
      let message
      try {
        message = JSON.parse(raw.toString())
      } catch {
        return ws.close(1007)
      }
      if (!peer.seat && message?.version !== protocol) {
        peer.send(
          JSON.stringify({
            type: 'error',
            fatal: true,
            message: 'The game has been updated. Reload to join.',
          })
        )
        return peer.close()
      }
      if (message?.type === 'leave') {
        rooms.disconnect(peer, now, true)
        return peer.close()
      }
      // Lobby updates broadcast to everyone. Charge them more against the same
      // budget, but allow legitimate actions arriving in a single network burst.
      if (message?.type !== 'input' && message?.type !== 'stop') allowance -= 4
      rooms.handle(peer, message, now)
      if (!peer.seat) peer.close()
    })
  })
  const pulse = setInterval(() => {
    for (const ws of [...sockets.clients, ...native.clients]) {
      if (heartbeat.has(ws)) {
        ws.terminate()
        continue
      }
      heartbeat.add(ws)
      if (ws.readyState === WebSocket.OPEN) ws.ping()
    }
    for (const [address, limit] of attempts) if (limit.until < Date.now()) attempts.delete(address)
  }, 12_000)
  // Fixed simulation intervals. Discard long stalls instead of trying to catch up
  // with a burst of work on the shared host.
  let last = performance.now(),
    accumulated = 0
  const timer = setInterval(() => {
    const now = performance.now()
    accumulated = Math.min(accumulated + (now - last), 100)
    last = now
    while (accumulated >= 1000 / 30) {
      accumulated -= 1000 / 30
      rooms.tick(Date.now())
    }
  }, 1000 / 60)
  const close = () => {
    clearInterval(timer)
    clearInterval(pulse)
    hosted?.close()
    for (const ws of [...sockets.clients, ...native.clients]) ws.terminate()
    native.close()
    sockets.close()
    server.close()
  }
  return { server, close }
}
