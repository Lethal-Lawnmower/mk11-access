# Krypt sounds

Most are provided by Amethyst and used with permission, see [the notice](../third_party/krypt-sounds/NOTICE.txt). Soul spires, services and dangers are computed by the mod.

Put a file with one of these names into `MK11Access/sounds/`. It is used from the next start of the game. Missing ones are computed.

| File | Heard | Notes |
|---|---|---|
| `way.wav` | from where the way goes | repeated up to 5 times a second: best under 0.15 seconds |
| `arrived.wav` | at the goal | up to a second |
| `chest.wav` | a closed chest near you | this and the next ones: every 2 seconds each, up to six things at once, so short (under 0.5 seconds) |
| `soul-spire.wav` | a soul spire | |
| `key-object.wav` | lever, chain, key object | |
| `door.wav` | closed door, gate | |
| `breakable-wall.wav` | weak wall, breakable door, hidden wall | up to a second |
| `breakable.wav` | pot, body; off at first | |
| `service.wav` | forge, shrine, kiosk | |
| `danger.wav` | axe, pendulum, smasher | about once a second, under 0.5 seconds |

Format: WAV, 16, 24 or 32 bit, 44100 Hz is best. Mono is best: stereo is mixed to one channel, because 3D sound sets the direction.
Dry, without echo, starting at once. Some high parts (above 4 kHz) help the ear find the direction; a pure low tone is hard to place. Similar loudness in all files.

Sounds in a release need a licence that allows sharing them, recorded in `third_party/PROVENANCE.md`.
