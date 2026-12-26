import { defineConfig } from 'vite'
import { viteSingleFile } from 'vite-plugin-singlefile'
import { readFileSync } from 'node:fs'
const notices = [
  'three',
  '@fontsource/barlow-condensed',
  '@fontsource/ibm-plex-mono',
  'qrcode',
  'dijkstrajs',
]
  .map((pkg) => {
    const file = pkg === 'dijkstrajs' ? 'LICENSE.md' : pkg === 'qrcode' ? 'license' : 'LICENSE'
    return pkg + '\n' + readFileSync('node_modules/' + pkg + '/' + file, 'utf8')
  })
  .join('\n\n')
export default defineConfig({
  server: { proxy: { '/ws': { target: 'ws://127.0.0.1:3200', ws: true } } },
  plugins: [
    viteSingleFile(),
    {
      name: 'bundle-licenses',
      transformIndexHtml: {
        order: 'post',
        handler(html) {
          return html.replace(
            '</body>',
            '<template id="licenses">' +
              notices.replaceAll('&', '&amp;').replaceAll('<', '&lt;') +
              '</template></body>'
          )
        },
      },
    },
  ],
  build: { target: 'es2022', reportCompressedSize: false },
})
