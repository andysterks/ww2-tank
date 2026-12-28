import { build } from 'esbuild'
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs'
import { gzipSync } from 'node:zlib'
import { buildAuthority } from './build-authority.mjs'

const authority = await buildAuthority()
const font = (family, weight) => {
  const path = 'node_modules/@fontsource/' + family
  const file = family + '-latin-' + weight + '-normal.woff2'
  const typeface = readFileSync(path + '/files/' + file).toString('base64')
  const license = readFileSync(path + '/LICENSE', 'utf8')
  return (
    '/* ' +
    license +
    ' */\n@font-face{font-family:' +
    family +
    ';font-weight:' +
    weight +
    ';font-display:swap;src:url(data:font/woff2;base64,' +
    typeface +
    ') format("woff2")}'
  )
}
const page = readFileSync('server/download.html', 'utf8').replace(
  '/* typefaces */',
  () => font('barlow-condensed', 800) + '\n' + font('ibm-plex-mono', 500)
)

mkdirSync('dist', { recursive: true })
writeFileSync('dist/index.html', page)
writeFileSync('dist/index.html.gz', gzipSync(page, { level: 9 }))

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
    __PATROL_PRIVACY__: JSON.stringify(readFileSync('server/privacy.html', 'utf8')),
    __PATROL_IMAGE__: JSON.stringify(readFileSync('server/forest-patrol.jpg').toString('base64')),
    'process.env.BUILD_REVISION': JSON.stringify(revision),
    'process.env.WS_NO_BUFFER_UTIL': '"1"',
    'process.env.WS_NO_UTF_8_VALIDATE': '"1"',
  },
})
