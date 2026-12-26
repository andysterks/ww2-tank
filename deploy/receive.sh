#!/usr/bin/env bash
# Install as /var/www/ww2-tank/deploy, owned by root. Used only as the forced
# command on the dedicated Actions key. No part of the supplied command is run.
set -eo pipefail
umask 077
export PATH=/usr/local/bin:/usr/bin:/bin
base=/var/www/ww2-tank
cd "$base"
exec 9>"$base/incoming/lock"
flock -w 10 9
command=${SSH_ORIGINAL_COMMAND:-}
revision='([0-9a-f]{40}|[0-9a-f]{64})'
if [[ $command =~ ^scp[[:space:]]-t[[:space:]]/var/www/ww2-tank/incoming/release\.tar$ ]]; then
    # The sink accepts a single ordinary file. Never use the client-supplied
    # filename or directory. Bound both the upload and how long it holds the lock.
    file=$(mktemp "$base/incoming/transfer.XXXXXXXX")
    trap 'rm -f -- "$file"' EXIT
    (ulimit -f 24576; timeout 120 /usr/bin/scp -t "$file")
    test -s "$file" && test -f "$file"
    mv -fT -- "$file" "$base/incoming/release.tar"
    exit 0
fi
if [[ ! $command =~ ^activate[[:space:]]$revision[[:space:]]([0-9a-f]{64})$ ]]; then
    echo 'Only a game upload or activation is allowed.' >&2
    exit 1
fi
ref=${BASH_REMATCH[1]}
digest=${BASH_REMATCH[2]}
archive="$base/incoming/release.tar"
printf '%s  %s\n' "$digest" "$archive" | sha256sum --check --status
export NVM_DIR="$HOME/.nvm"
. "$NVM_DIR/nvm.sh" --no-use
export PATH="$NVM_DIR/versions/node/$(nvm version default)/bin:$PATH"
[[ $(node -p 'process.versions.node.split(".")[0]') = 24 ]]
systemctl is-active --quiet pm2-root
kill -0 "$(cat "$HOME/.pm2/pm2.pid")"
set -u
old=$(readlink "$base/current" || true)
if [[ -n $old && ! $old =~ ^releases/$revision\.[[:alnum:]]{8}$ ]]; then
    echo 'Unexpected active release. Stopping.' >&2
    exit 1
fi
new=0
if ! pm2 describe ww2-tank >/dev/null 2>&1; then
    [[ -z $(ss -H -tln 'sport = :3200') ]] || { echo 'Port 3200 is occupied.' >&2; exit 1; }
    new=1
else
    # A process with the same name must belong to this installation.
    [[ -n $old ]] && pm2 describe ww2-tank --no-color | grep -F "$base/launch.cjs" >/dev/null || exit 1
fi
dir=$(mktemp -d "$base/releases/$ref.XXXXXXXX")
python3 -I "$base/unpack.py" "$archive" "$dir"
rm -- "$archive"
chmod 755 "$dir"
activate() {
    ln -s "$1" "$base/incoming/next"
    mv -Tf -- "$base/incoming/next" "$base/current"
}
check() {
    local url=http://127.0.0.1:3200/healthz
    for attempt in {1..20}; do
        if curl -fs --max-time 2 "$url" | grep -F "\"revision\":\"$ref\"" >/dev/null; then
            if [[ -e /etc/letsencrypt/live/tanks.sterkowitz.com/fullchain.pem ]]; then
                curl -fsS --max-time 6 --resolve tanks.sterkowitz.com:443:127.0.0.1 \
                    https://tanks.sterkowitz.com/healthz | grep -F "\"revision\":\"$ref\"" >/dev/null || return 1
            fi
            return 0
        fi
        sleep 0.5
    done
    return 1
}
rollback() {
    echo 'Health check or process activation failed. Reverting this game only.' >&2
    if [[ -n $old ]]; then
        activate "$old"
        pm2 restart ww2-tank >/dev/null
    else
        if pm2 describe ww2-tank >/dev/null 2>&1; then pm2 delete ww2-tank >/dev/null; fi
        unlink "$base/current"
    fi
    exit 1
}
activate "${dir#"$base/"}"
if ((new)); then
    pm2 start ecosystem.config.cjs --only ww2-tank >/dev/null || rollback
else
    pm2 restart ww2-tank >/dev/null || rollback
fi
check || rollback
if ((new)); then
    dump="$HOME/.pm2/dump.pm2"
    if [[ -f $dump ]]; then cp -p -- "$dump" "$dump.bak-$(date -u +%Y%m%d-%H%M%S)"; fi
    pm2 save >/dev/null || rollback
fi
# Keep the previous good build for rollback. Only purge our three known files
# from older release directories, leaving anything unexpected alone.
for path in "$base"/releases/*; do
    [[ -d $path && ! -L $path && $path != "$dir" && $path != "$base/$old" ]] || continue
    [[ ${path##*/} =~ ^$revision\.[[:alnum:]]{8}$ ]] || continue
    rm -f -- "$path/index.html" "$path/index.html.gz" "$path/server.cjs"
    rmdir -- "$path" 2>/dev/null || true
done
echo "Healthy game revision $ref"
