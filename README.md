# Smart home screen

Software for a 4" touch panel (Guition ESP32-4848S040C_I, ESP32-S3) that shows:

- whether there is grid power, and how long the battery will last (Deye inverter); a tap shows the battery charge through the day
- the room temperature and heating (Salus RT310i thermostat); a tap shows its schedule and sets a temperature until the next step of it
- when the light is expected back (Yasno outage schedule, Ukraine); a tap shows all known power cuts for 7 days
- air raid alerts for a city of Ukraine (alerts.in.ua, needs a free token); a tap shows what the threat is and what is
  happening elsewhere in the region. It can be late: follow the official siren too
- three small games: 2048, Animals, and Brown card, which teaches English sentences with "have"
- turning a Twinkly light string on and off and setting its brightness, over the home's own Wi-Fi
- City Drive: a tiny 3D city with cars and police

It installs new versions over Wi-Fi from the releases of this repository, by itself, about 10 minutes after they appear. The board accepts
only releases signed with the owner's key, and goes back to the old version if a new one
does not work.

Logins are never part of the program. They are sent to the board once over USB with
`grid-light-4inch/tools/device_logins.py`, from a `device_logins.json` that git ignores.

The location is used for the alerts and for the temperature outside (open-meteo.com), shown beside the clock
with an umbrella or a snowflake when rain or snow is expected in the next 6 hours. It is
found from the internet address (ip-api.com), which is only a guess. Choose it by hand in Settings, "Location". Dnipro is
used when it cannot be found.

Fonts: Montserrat, SIL Open Font License. How to build and test: see [AGENTS.md](AGENTS.md).
