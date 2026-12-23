# Safety

DeskQi puts a power transmitter and moving machinery inside furniture,
and a camera above it. Treat it like the electrical/mechanical device it
is.

> Design + simulation only: not built, not tested on hardware, and no
> hardware test is planned. These are design rules, not verified
> behaviour.

## Heat (the main risk)

- Wireless charging wastes 20–40 % of the power as heat in coil and phone.
  In an enclosed desk cavity that heat has nowhere to go.
- The firmware's thermal cutoff (NTC on the coil, default pause at 55 °C)
  is **not optional**. Never run the Qi module in the desk without it.
- Ventilate the cavity: slots at the back, fan if the cavity runs hot.
- Never charge through a thick panel "to see if it still works" — weak
  coupling means the module drives harder and everything gets hotter.

## Foreign objects

- Keys, coins, foil, or a metal phone plate on the surface above an active
  coil can heat up fast (induction). Qi modules have foreign-object
  detection (FOD); use a module that implements it, and don't defeat it.
- Locating only enables the coil in short probe pulses until a valid
  receiver answers — keep it that way. Don't "just leave the coil on".
  The camera path probes far less than a scan, but the rule is the same.

## Electrical

- 12 V at several amps can melt thin wire and start fires on a short. Fuse
  the 12 V input (3–5 A), use wire rated for the current, insulate joints.
- Keep mains (PSU input side) inside a proper enclosed supply. No open
  mains wiring in a wooden desk, ever.
- Disconnect power before rewiring; never unplug steppers under power.

## Mechanical

- A gantry that can move a carriage can pinch fingers during debugging.
  Keep hands out while it homes/scans; the serial `stop` command and
  cutting driver enable are your e-stop — know where they are.
- Secure the desktop panel so it can't drop onto the mechanism (or hands).

## Camera privacy

- The camera above the desk feeds the weak PC beside it, which processes
  frames **locally** and sends the ESP32 only the phone centre
  coordinates and a confidence. No image is stored, and no frame ever
  leaves the PC. The PC itself is an ordinary computer on your desk:
  keep it patched and off the open internet like any other machine.
- Point it at the desk surface only, keep its field of view as tight as
  the charging area allows, and give it a physical cover or a hard power
  switch. A camera over a desk is a trust decision, not just a sensor.
- No cloud camera, no account, no upload path. If a future version cannot
  keep processing local, it does not ship with a camera.

## Phones and people

- Only charge devices designed for Qi. Remove metal plates/magnetic mounts
  from the phone back unless they're Qi/MagSafe-rated and centred.
- This is an uncertified hobby design, unbuilt and untested. Nothing
  here is a safety certification.
- Pacemakers/implants: follow the same guidance as any Qi charger —
  keep distance from the active coil area.
