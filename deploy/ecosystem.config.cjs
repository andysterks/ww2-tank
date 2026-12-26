module.exports = {
  apps: [
    {
      name: 'ww2-tank',
      cwd: '/var/www/ww2-tank',
      script: './launch.cjs',
      interpreter: 'none',
      exec_mode: 'fork',
      instances: 1,
      autorestart: true,
      restart_delay: 1000,
      max_restarts: 5,
      max_memory_restart: '256M',
      watch: false,
      time: true,
    },
  ],
}
