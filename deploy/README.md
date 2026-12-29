# Forest Patrol deployment

[Deploy to DigitalOcean](../.github/workflows/deploy.yml) builds and tests every push to `main`. The same workflow accepts a manual run on `main`. Pull requests only run checks. The runner installs locked dependencies on Node 24, builds the Windows multiplayer service and download page, tests both, and packages exactly three files.

The deployment job consumes that tested archive. It has no checkout and uses the `production` GitHub environment restricted to the `main` branch. Configure `SSH_HOST`, `SSH_USER`, `SSH_PRIVATE_KEY` and `SSH_KNOWN_HOSTS` in that environment. The known-hosts entry must match the SSH server's verified Ed25519 public key. Never put private credentials in a release or this repository.

## Hosted Windows games

The existing HTTPS virtual host forwards `/patrol` upgrades to the game server. The retired `/ws` endpoint refuses connections. Windows rooms run in a separate worker inside the server bundle. CI compiles the game rules to WebAssembly with a checksum-pinned wasi-sdk download. The host needs no Unreal installation, new ports or compiler. `npm run test:hosted` starts its own loopback service and checks the real compiled binary protocol.

Check `/healthz` for the deployed revision, platform `windows`, Windows protocol 7 and Ambush capability 6. Ambush clients on capabilities 4 and 5 can still host and join rooms matching their own version. Each room uses its host's road and gun placement rules. The service supports two to six players in a private Ambush room and up to three on Forest Patrol. Restarting the service ends active sessions. Games and room codes are held only in memory.

The Windows [download page](https://tanks.sterkowitz.com/download) ships as `index.html` and `index.html.gz`. Both `/` and `/download` serve it. The screenshot and privacy page ship inside `server.cjs`. The button follows the latest public GitHub Release. Use the [Windows release instructions](../Unreal/Launcher/README.md) to publish the matching Windows build after a successful deployment. No executable is stored on the web server.

## One-time host files

The administrator authorizes a dedicated key with the forced command `restrict,command="/var/www/ww2-tank/deploy"`. The root-owned files below are installed separately from game releases. Review any future changes to them separately. Pushing a commit does not replace them.

| Repository file | Installed location | Mode |
| --- | --- | --- |
| `receive.sh` | `/var/www/ww2-tank/deploy` | 0700 |
| `unpack.py` | `/var/www/ww2-tank/unpack.py` | 0600 |
| `launch.cjs` | `/var/www/ww2-tank/launch.cjs` | 0700 |
| `ecosystem.config.cjs` | `/var/www/ww2-tank/ecosystem.config.cjs` | 0600 |
| `tanks.sterkowitz.com.conf` | `/etc/nginx/sites-available/tanks.sterkowitz.com` with an enabled symlink | 0644 |

The nginx template is for first-time HTTP bootstrap. Keep the installed HTTPS configuration managed by Certbot. Only reload nginx following a successful configuration test. The normal release workflow leaves nginx, certificates, unrelated apps and system settings alone.

## Releases

The forced command accepts a single SCP upload to `incoming/release.tar`, then `activate <commit> <archive-sha256>`. It checks the digest and validates archive members before switching `current` to a new versioned directory under `releases/`. The game directory and releases are traversable by the runtime. The incoming directory is root-only.

Root PM2 supervises one process named `ww2-tank`. The fixed launcher drops groups and root privileges before loading the game, which binds only to `127.0.0.1:3200`. The build bundles required libraries on the runner. No package installation, database, environment file, or build toolchain is needed on the server. The service keeps match state in memory. Deploy between matches when possible.

The first activation checks the loopback port and saves the PM2 process list after backing up the existing dump. Subsequent activations restart only the named game process. If the new revision fails its local health check or the installed HTTPS proxy check, the helper restores the previous build. The last healthy release stays available. To return to an earlier source revision through CI, revert the relevant commit on `main` and let the checks and deployment run again.

## Verification

- Check the revision at [the health endpoint](https://tanks.sterkowitz.com/healthz) against the workflow commit.
- Run `npm run test:release` to verify the standalone package. For live private matches, use the Windows [hosted checks](../Unreal/README.md#build-and-check).
- Confirm the existing applications and proxy hosts retain their previous status after any server setup.
