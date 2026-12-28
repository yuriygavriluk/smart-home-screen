# Smart home screen

Software for a 4" touch panel (Guition ESP32-4848S040C_I, ESP32-S3) that shows:

- whether there is grid power, and how long the battery will last (Deye inverter)
- the room temperature and heating (Salus RT310i thermostat)
- when the light is expected back (Yasno outage schedule, Ukraine); a tap shows all known power cuts for 7 days
- three small games: 2048, Animals, and Brown card, which teaches English sentences with "have"
- City Drive: a tiny 3D city with cars and police

It installs new versions over Wi-Fi from the releases of this repository. The board accepts
only releases signed with the owner's key, and goes back to the old version if a new one
does not work.

Logins are never part of the program. They are sent to the board once over USB with
`grid-light-4inch/tools/device_logins.py`, from a `device_logins.json` that git ignores.

Fonts: Montserrat, SIL Open Font License. How to build and test: see [AGENTS.md](AGENTS.md).
