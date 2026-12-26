const paths = {
  driver:
    '<circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="2.5"/><path d="m4 8 6 3m10-3-6 3m-2 4v6"/>',
  gunner: '<circle cx="12" cy="12" r="8"/><path d="M12 1v7m0 8v7M1 12h7m8 0h7M10 12h4m-2-2v4"/>',
  commander:
    '<circle cx="6.2" cy="15.5" r="4.4"/><circle cx="17.8" cy="15.5" r="4.4"/><path d="M2 14.8 5.5 5h4l1 9m3 0 1-9h4l3.5 9.8M10.5 10h3"/>',
  overhead: '<path d="m2 8 10-5 10 5-10 5Zm0 5 10 5 10-5m-20 4 10 5 10-5"/>',
  first:
    '<path d="M3 8V4h4m10 0h4v4M3 16v4h4m10 0h4v-4"/><circle cx="12" cy="12" r="4"/><path d="M12 7v2m0 6v2M7 12h2m6 0h2"/>',
  hull: '<rect x="4" y="4" width="16" height="16" rx="2"/><path d="M8 4v16m8-16v16M12 1v8"/><circle cx="12" cy="12" r="3"/>',
  pin: '<path d="M12 22C9 19 4 14.5 4 9a8 8 0 1 1 16 0c0 5.5-5 10-8 13Z"/><circle cx="12" cy="9" r="2.5"/>',
  wrench:
    '<path d="M14 3a6 6 0 0 0-3 7l-8.2 8.2a2.3 2.3 0 0 0 3.2 3.2l8.2-8.2a6 6 0 0 0 7-7l-3.6 3.6-3.5-3.5L17.5 3A6 6 0 0 0 14 3Z"/>',
  squad:
    '<circle cx="9" cy="7" r="3.6"/><path d="M2 20v-1a7 7 0 0 1 14 0v1M16 4a3.5 3.5 0 0 1 0 6.5M18 13q4 1.5 4 7"/>',
  link: '<path d="m10 14 4-4M9 6l1.5-1.5a6 6 0 0 1 8.5 8.5l-1 1M15 18l-1.5 1.5A6 6 0 0 1 5 11l1-1"/>',
  signal: '<path d="M3 20v-3m6 3v-8m6 8V8m6 12V4"/>',
  pause: '<path fill="currentColor" stroke="none" d="M5 4h5v16H5zM14 4h5v16h-5z"/>',
  audio: '<path d="M3 9h4l5-4v14l-5-4H3zM16 8q4 4 0 8m3-11q7 7 0 14"/>',
  silent: '<path d="M3 9h4l5-4v14l-5-4H3zM16 9l6 6m0-6-6 6"/>',
  help: '<circle cx="12" cy="12" r="9"/><path d="M9 9a3 3 0 1 1 4 3q-1 .5-1 2m0 2.8v.2"/>',
  close: '<path d="m5 5 14 14M19 5 5 19"/>',
  swap: '<path d="M3 8h17l-4-4m5 12H4l4 4"/>',
  goal: '<path d="M12 2 22 12 12 22 2 12Z"/><path fill="currentColor" d="m12 9 3 3-3 3-3-3Z"/>',
  aim: '<circle cx="12" cy="12" r="7"/><path d="M12 1v7m0 8v7M1 12h7m8 0h7"/>',
  armor: '<path d="M12 2 3 5v6q1 7 9 11 8-4 9-11V5Z" fill="currentColor" stroke="none"/>',
  mouse:
    '<rect x="5" y="2" width="14" height="20" rx="7"/><path d="M5 11h14M12 2v9"/><path fill="currentColor" stroke="none" d="M12 2Q5 2 5 11h7Z"/>',
  drag: '<rect x="5" y="2" width="14" height="20" rx="7"/><path d="M5 11h14M12 2v9"/><path fill="currentColor" stroke="none" d="M12 2q7 0 7 9h-7Z"/>',
  zoom: '<rect x="5" y="2" width="14" height="20" rx="7"/><path d="M12 6v5" stroke-width="3"/>',
  reset: '<path d="M4 4v6h6M4 10a8 8 0 1 1 1 7"/>',
  play: '<path d="M6 3v18l14-9Z" fill="currentColor" stroke="none"/>',
}
export const icon = (k: keyof typeof paths) =>
  '<svg aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">' +
  paths[k] +
  '</svg>'
export const badge = `<svg class="badge" aria-hidden="true" viewBox="0 0 60 68">
<path fill="#171f19" stroke="#dec991" stroke-width="2" d="M3 3h54v35Q57 51 30 65 3 51 3 38Z"/>
<path fill="#5b6443" d="M7 7h46v30Q53 48 30 60 7 48 7 37Z"/>
<path fill="#ffda7a" d="m30 8 4.2 12.4H47l-10.3 7.5 4 12.1L30 32.5 19.4 40l4-12.1L13 20.4h12.8Z"/>
<path fill="#dec991" d="M10 35 30 46l20-11v6L30 52 10 41Z"/></svg>`
export function shell(he: boolean) {
  const id = he ? 'h' : 'a'
  return `<svg class="shell" viewBox="0 0 23 54" aria-hidden="true">
 <defs>
 <linearGradient id="${id}brass"><stop stop-color="#83542b"/><stop offset=".2" stop-color="#d8a450"/><stop offset=".39" stop-color="#ffe39a"/><stop offset=".58" stop-color="#bb8132"/><stop offset="1" stop-color="#755128"/></linearGradient>
 <linearGradient id="${id}head"><stop stop-color="${he ? '#3c4329' : '#444746'}"/><stop offset=".36" stop-color="${he ? '#bcc474' : '#ebeddf'}"/><stop offset=".7" stop-color="${he ? '#6c7837' : '#757971'}"/><stop offset="1" stop-color="#323831"/></linearGradient>
 </defs>
 <path fill="url(#${id}head)" d="M5 25V13L10 2h3l5 11v12Z"/><path fill="${he ? '#faab32' : '#303434'}" d="M5 15h13v3H5z"/>
 <path fill="url(#${id}brass)" d="M4 23h15l1 25H3zM2 49h19v3H2z"/>
 <path stroke="#f8d481" d="M4 23h15M4 26h15"/></svg>`
}
