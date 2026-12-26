#!/usr/bin/env -S /usr/local/bin/node --max-old-space-size=192
// The root PM2 service supervises this fixed launcher. Drop privileges and
// discard inherited configuration before loading anything from the release.
'use strict'
process.umask(0o077)
process.setgroups([])
process.setgid('nogroup')
process.setuid('nobody')
if (process.getuid() === 0 || process.getgid() === 0) throw new Error('Cannot drop privileges')
for (const key of Object.keys(process.env)) delete process.env[key]
Object.assign(process.env, {
  NODE_ENV: 'production',
  PUBLIC_ORIGIN: 'https://tanks.sterkowitz.com',
  PORT: '3200',
})
require('./current/server.cjs')
