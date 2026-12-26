import { defineConfig } from 'vite'
import { viteSingleFile } from 'vite-plugin-singlefile'
import { readFileSync } from 'node:fs'
const notices = ['three', '@fontsource/barlow-condensed', '@fontsource/ibm-plex-mono']
  .map((pkg) => pkg + '\n' + readFileSync('node_modules/' + pkg + '/LICENSE', 'utf8'))
  .join('\n\n')
export default defineConfig({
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
