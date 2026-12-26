import { createApp } from './app.ts'

const port = Number(process.env.PORT || 3200)
const origin = process.env.PUBLIC_ORIGIN
if (process.env.NODE_ENV === 'production' && !origin) throw new Error('Set PUBLIC_ORIGIN for production.')
const app = createApp({ root: __dirname, origin, revision: process.env.BUILD_REVISION })
app.server.listen(port, '127.0.0.1', () => console.log('Forest Patrol listening on 127.0.0.1:' + port))
process.on('SIGINT', app.close)
process.on('SIGTERM', app.close)
