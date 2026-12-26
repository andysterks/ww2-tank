import { createServer } from 'node:http'
import { networkInterfaces } from 'node:os'
import { readFile, mkdir } from 'node:fs/promises'
import QRImage from 'qrcode'
import { fileURLToPath } from 'node:url'
import { randomBytes } from 'node:crypto'
import QR from 'qrcode-terminal'

const local = /^10\.|^192\.168\.|^172\.(1[6-9]|2\d|3[01])\./
const adapters = Object.entries(networkInterfaces())
  .flatMap(([name, addresses]) =>
    addresses
      .filter((a) => a.family === 'IPv4' && !a.internal && local.test(a.address))
      .map((a) => ({
        name,
        address: a.address,
        priority: /wi-?fi|wireless|wlan/i.test(name)
          ? 0
          : /virtual|vpn|vEthernet|VMware|WSL/i.test(name)
            ? 2
            : 1,
      }))
  )
  .sort((a, b) => a.priority - b.priority)
const check = process.argv.includes('--check')
const host = check ? '127.0.0.1' : adapters[0]?.address
if (!host) {
  console.error(
    'No private IPv4 connection found. Connect your PC to your home network and reopen this launcher.'
  )
  process.exit(1)
}
const build = new URL('../dist/index.html', import.meta.url)
const game = await readFile(build)
const route = '/' + randomBytes(12).toString('hex')
const server = createServer(async (request, response) => {
  if (request.url !== route || !['GET', 'HEAD'].includes(request.method)) {
    response.writeHead(404).end()
    return
  }
  // Refresh a running session after a rebuild without changing the QR link.
  const latest = await readFile(build).catch(() => game)
  response.writeHead(200, {
    'Content-Type': 'text/html; charset=utf-8',
    'Cache-Control': 'no-store',
    'Referrer-Policy': 'no-referrer',
    'Content-Length': latest.length,
  })
  response.end(latest)
})
server.listen(0, host, async () => {
  const url = 'http://' + host + ':' + server.address().port + route
  if (check) {
    try {
      const loaded = Buffer.from(await (await fetch(url)).arrayBuffer())
      if (!loaded.equals(game) || (await fetch(url + '/package.json')).status !== 404)
        throw Error('Unexpected phone response')
      QR.generate(url, { small: true }, (code) => {
        if (!code.length) throw Error('Missing QR')
      })
      const { default: decode } = await import('jsqr')
      const { PNG } = await import('pngjs')
      const image = PNG.sync.read(await QRImage.toBuffer(url, { scale: 10, margin: 4 }))
      if (decode(image.data, image.width, image.height)?.data !== url)
        throw Error('QR code does not match the game URL')
      console.log('Loopback test passed. QR code and game verified. Other paths are unavailable.')
    } finally {
      server.close()
    }
    return
  }
  await mkdir(new URL('../scratch/', import.meta.url), { recursive: true })
  const output = fileURLToPath(new URL('../scratch/phone-qr.png', import.meta.url))
  await QRImage.toFile(output, url, { scale: 10, margin: 4 })
  console.log('\n  ARDENNES  /  FOREST PATROL\n\n  Connect your phone to the same home network as this PC.')
  console.log('  Scan the code with the phone camera and open in Chrome.\n')
  QR.generate(url, { small: true }, (code) =>
    console.log(
      code
        .trimEnd()
        .split('\n')
        .map((line) => '     ' + line)
        .join('\n')
    )
  )
  console.log('\n  Or enter this address in Chrome on your phone\n  ' + url)
  console.log('\n  Larger QR image\n  ' + output)
  console.log('\n  This PC is sharing the game file on ' + adapters[0].name + ' for 15 minutes.')
  console.log('  Close this window to stop sharing. The game can keep running once loaded.')
  setTimeout(() => server.close(), 15 * 60 * 1000)
})
