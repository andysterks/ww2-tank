import { createServer } from 'node:http'
import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { WebSocketServer, WebSocket } from 'ws'
import type { Hosted } from './hosted.ts'
import { maxClientBytes } from './authority/packets.ts'

interface Options {
  root: string
  behindProxy?: boolean
  revision?: string
  hosted: Hosted
  download: { image: Buffer; privacy: Buffer }
}
export function createApp({ root, behindProxy, hosted, download, revision = 'development' }: Options) {
  const html = readFileSync(join(root, 'index.html'))
  const packed = readFileSync(join(root, 'index.html.gz'))
  const health = JSON.stringify({
    ok: true,
    platform: 'windows',
    revision,
    windows: hosted.version,
    ambush: 4,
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
    res.setHeader(
      'Content-Security-Policy',
      "default-src 'none'; style-src 'unsafe-inline'; img-src 'self' data:; font-src data:; base-uri 'none'; frame-ancestors 'none'"
    )
    if (url === '/privacy' || url === '/download/forest-patrol.jpg') {
      const image = url.endsWith('.jpg')
      const bytes = image ? download.image : download.privacy
      res.setHeader('Cache-Control', image ? 'public, max-age=3600' : 'no-cache')
      res.writeHead(200, {
        'Content-Type': image ? 'image/jpeg' : 'text/html; charset=utf-8',
        'Content-Length': bytes.length,
      })
      return res.end(bytes)
    }
    if (url !== '/' && url !== '/index.html' && url !== '/download' && url !== '/download/')
      return res.writeHead(404).end()
    const useGzip = (req.headers['accept-encoding'] ?? '').split(',').some((hint) => {
      const [coding, weight] = hint
        .trim()
        .toLowerCase()
        .split(/\s*;\s*q=/)
      return coding === 'gzip' && (weight === undefined || Number(weight) > 0)
    })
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

  const native = new WebSocketServer({
    noServer: true,
    maxPayload: maxClientBytes,
    perMessageDeflate: false,
  })
  const attempts = new Map<string, { count: number; until: number }>()
  server.on('upgrade', (req, socket, head) => {
    const address = behindProxy
      ? String(req.headers['x-real-ip'] ?? req.socket.remoteAddress)
      : String(req.socket.remoteAddress)
    const fail = (status: string) => socket.end('HTTP/1.1 ' + status + '\r\nConnection: close\r\n\r\n')
    if (req.url !== '/patrol' || req.headers['x-forest-patrol'] !== 'windows') return fail('403 Forbidden')
    const now = Date.now()
    let limit = attempts.get(address)
    if (!limit || limit.until < now) {
      limit = { count: 0, until: now + 60_000 }
      attempts.set(address, limit)
    }
    if (++limit.count > 40 || native.clients.size >= 28) return fail('429 Too Many Requests')
    native.handleUpgrade(req, socket, head, (ws) => native.emit('connection', ws, req))
  })
  const heartbeat = new WeakSet<WebSocket>()
  native.on('connection', (ws) => {
    ws.on('error', () => ws.terminate())
    ws.on('pong', () => heartbeat.delete(ws))
    hosted.accept(ws)
  })
  const pulse = setInterval(() => {
    for (const ws of native.clients) {
      if (heartbeat.has(ws)) {
        ws.terminate()
        continue
      }
      heartbeat.add(ws)
      if (ws.readyState === WebSocket.OPEN) ws.ping()
    }
    for (const [address, limit] of attempts) if (limit.until < Date.now()) attempts.delete(address)
  }, 12_000)
  const close = () => {
    clearInterval(pulse)
    hosted.close()
    for (const ws of native.clients) ws.terminate()
    native.close()
    server.close()
  }
  return { server, close }
}
