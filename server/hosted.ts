import { Worker } from 'node:worker_threads'
import { WebSocket } from 'ws'
import type { Request, Reply } from './authority/worker.ts'
import { maxClientBytes } from './authority/packets.ts'

export interface Hosted {
  version: number
  layout: number
  accept(socket: WebSocket): void
  close(): void
}

// The worker is the same standalone server bundle, with no additional files.
// Bound the player count, per-socket rate, queues and worker memory separately
// from the browser game so neither mode can occupy the other's seats.
export async function startHosted(file: string): Promise<Hosted> {
  const sockets = new Map<number, WebSocket>()
  const worker = new Worker(file, {
    workerData: 'patrol',
    resourceLimits: { maxOldGenerationSizeMb: 40, maxYoungGenerationSizeMb: 8 },
  })
  const info = await new Promise<{ version: number; layout: number }>((resolve, reject) => {
    worker.once('message', resolve)
    worker.once('error', reject)
    worker.once('exit', () => reject(Error('Crew worker exited during startup')))
  })
  let next = 0,
    closed = false
  const send = (request: Request) => worker.postMessage(request)
  worker.on('message', ({ id, bytes, close }: Reply) => {
    const ws = sockets.get(id)
    if (ws?.readyState !== WebSocket.OPEN) return
    if (ws.bufferedAmount > 96 * 1024) return ws.terminate()
    if (bytes) ws.send(bytes)
    if (close) ws.close(1000)
  })
  worker.on('error', () => console.error('Hosted crew worker stopped.'))
  worker.once('exit', () => {
    for (const ws of sockets.values()) ws.terminate()
    if (!closed) {
      closed = true
      // Keep HTTP and existing browser games available on a worker failure.
      console.error('Windows co-op is unavailable.')
    }
  })
  return {
    ...info,
    accept(ws) {
      if (closed || sockets.size >= 28) return ws.close(1013)
      const id = ++next
      sockets.set(id, ws)
      const hello = setTimeout(() => ws.terminate(), 8_000)
      let budget = 56,
        previous = performance.now(),
        first = true
      ws.once('close', () => {
        clearTimeout(hello)
        sockets.delete(id)
        if (!closed) send({ id })
      })
      ws.on('message', (data, binary) => {
        if (ws.readyState !== WebSocket.OPEN || closed) return
        const now = performance.now()
        budget = Math.min(56, budget + (now - previous) * 0.055)
        previous = now
        if (
          !binary ||
          !Buffer.isBuffer(data) ||
          data.length > maxClientBytes ||
          !data.length ||
          (first ? data[0] !== 1 : data[0] === 1)
        )
          return ws.close(1008)
        budget -= data[0] === 3 || data[0] === 9 ? 1 : 6
        if (budget < 0) return ws.terminate()
        first = false
        clearTimeout(hello)
        send({ id, bytes: Uint8Array.from(data) })
      })
    },
    close() {
      closed = true
      void worker.terminate()
    },
  }
}
