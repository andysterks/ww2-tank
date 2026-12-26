import { build } from 'esbuild'
import { readFileSync, writeFileSync } from 'node:fs'
import { gzipSync } from 'node:zlib'
import { buildAuthority } from './build-authority.mjs'

const authority = await buildAuthority()

const revision = process.env.GITHUB_SHA || 'development'
// Produce a complete release on the runner, including the WebSocket library.
// Production never runs package install scripts or builds on the shared droplet.
await build({
  entryPoints: ['server/index.ts'],
  outfile: 'dist/server.cjs',
  platform: 'node',
  target: 'node24',
  format: 'cjs',
  bundle: true,
  banner: { js: '/* ws\n' + readFileSync('node_modules/ws/LICENSE', 'utf8') + '\n*/' },
  define: {
    __PATROL_MODULE__: JSON.stringify(authority.toString('base64')),
    'process.env.BUILD_REVISION': JSON.stringify(revision),
    'process.env.WS_NO_BUFFER_UTIL': '"1"',
    'process.env.WS_NO_UTF_8_VALIDATE': '"1"',
  },
})
writeFileSync('dist/index.html.gz', gzipSync(readFileSync('dist/index.html'), { level: 9 }))
