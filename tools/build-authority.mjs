import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { createReadStream, existsSync, mkdirSync, readdirSync, readFileSync, renameSync } from 'node:fs'
import { join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

// GitHub builds the portable C++ simulation. The droplet never needs a
// compiler, engine installation, SDK, package registry or writable directory.
const root = fileURLToPath(new URL('../', import.meta.url))
const work = join(root, 'scratch')
const target = join(work, 'patrol.wasm')
const windows = process.platform === 'win32'
const platform = windows ? 'windows' : 'linux'
const version = 'wasi-sdk-35.0-x86_64-' + platform
const sdk = process.env.WASI_SDK_PATH || join(work, version)
const compiler = join(sdk, 'bin', windows ? 'clang++.exe' : 'clang++')
const hashes = {
  linux: '92848e3c1e3ba924d88489232ab916af7e7ff143ae9dd5f0e437ee0ba4e88d72',
  windows: '1b7b1a913800d15a033e70ec0d2ea5809023e683e08d0d57fd88c752545935ab',
}
const run = (cmd, args) => execFileSync(cmd, args, { stdio: 'inherit', windowsHide: true })

async function install() {
  if (existsSync(compiler)) return
  if (process.env.WASI_SDK_PATH || process.arch !== 'x64' || !['win32', 'linux'].includes(process.platform))
    throw Error('Set WASI_SDK_PATH to a wasi-sdk 35 installation with bin/clang++.')
  const name = version + '.tar.gz'
  const archive = join(work, name)
  if (!existsSync(archive)) {
    const url = 'https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-35/' + name
    console.log('Downloading ' + name)
    run('curl', ['--proto', '=https', '--retry', '3', '-fsSL', url, '-o', archive + '.part'])
    renameSync(archive + '.part', archive)
  }
  const digest = createHash('sha256')
  for await (const chunk of createReadStream(archive)) digest.update(chunk)
  if (digest.digest('hex') !== hashes[platform]) throw Error('Unexpected wasi-sdk archive checksum')
  run('tar', ['-xf', archive, '-C', work])
}

export async function buildAuthority() {
  mkdirSync(work, { recursive: true })
  await install()
  const sim = join(root, 'Unreal/Source/ForestPatrol/Private/Simulation')
  run(compiler, [
    '-std=c++20',
    '-O3',
    '-fno-exceptions',
    '-ffp-contract=off',
    '-Wall',
    '-Wextra',
    '-Werror',
    '-mexec-model=reactor',
    '-Wl,--strip-all',
    '-Wl,--max-memory=8388608',
    '-I' + sim,
    '-I' + join(sim, '..'),
    // Use the same portable steel geometry as the desktop. Only the
    // collision surfaces and their dependencies survive dead code removal.
    ...['Form', 'Armor', 'Steel', 'Cookoff', 'TurretFlight'].map((file) =>
      join(sim, '..', 'Art', file + '.cpp')
    ),
    join(root, 'server/authority/Room.cpp'),
    ...readdirSync(sim)
      .filter((file) => file.endsWith('.cpp'))
      .sort()
      .map((file) => join(sim, file)),
    '-o',
    target,
  ])
  const wasm = readFileSync(target)
  const module = new WebAssembly.Module(wasm)
  const imports = WebAssembly.Module.imports(module)
  // libc++ retains references to these for diagnostic/abort paths. The
  // runtime supplies traps and never grants the module WASI capabilities.
  const blocked = ['fd_close', 'fd_seek', 'fd_write', 'poll_oneoff']
  for (const symbol of imports)
    if (
      symbol.module !== 'wasi_snapshot_preview1' ||
      !blocked.includes(symbol.name) ||
      symbol.kind !== 'function'
    )
      throw Error('Unexpected host import ' + symbol.name)
  console.log('Built the shared patrol simulation (' + wasm.length + ' bytes).')
  return wasm
}
if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) await buildAuthority()
