import { createApp } from './app.ts'
import { isMainThread, workerData } from 'node:worker_threads'
import { serveRooms } from './authority/worker.ts'
import { startHosted } from './hosted.ts'

declare const __PATROL_MODULE__: string
declare const __PATROL_PAGE__: string
declare const __PATROL_PRIVACY__: string
declare const __PATROL_IMAGE__: string
async function main() {
  const port = Number(process.env.PORT || 3200)
  const origin = process.env.PUBLIC_ORIGIN
  if (process.env.NODE_ENV === 'production' && !origin) throw new Error('Set PUBLIC_ORIGIN for production.')
  const hosted = await startHosted(__filename)
  const download = {
    page: Buffer.from(__PATROL_PAGE__),
    privacy: Buffer.from(__PATROL_PRIVACY__),
    image: Buffer.from(__PATROL_IMAGE__, 'base64'),
  }
  const app = createApp({ root: __dirname, origin, revision: process.env.BUILD_REVISION, hosted, download })
  app.server.listen(port, '127.0.0.1', () => console.log('Forest Patrol listening on 127.0.0.1:' + port))
  process.on('SIGINT', app.close)
  process.on('SIGTERM', app.close)
}
if (isMainThread) void main()
else if (workerData === 'patrol') serveRooms(Buffer.from(__PATROL_MODULE__, 'base64'))
