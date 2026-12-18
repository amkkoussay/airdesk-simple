# Safety

AirDesk puts a power transmitter and moving machinery inside furniture.
Treat it like the electrical/mechanical device it is.

## Heat (the main risk)

- Wireless charging wastes 20–40 % of the power as heat in coil and phone.
  In an enclosed desk cavity that heat has nowhere to go.
- The firmware's thermal cutoff (NTC on the coil, default pause at 55 °C)
  is **not optional**. Never run the Qi module in the desk without it.
- Ventilate the cavity: slots at the back, fan if the prototype runs hot.
- Never charge through a thick panel "to see if it still works" — weak
  coupling means the module drives harder and everything gets hotter.

## Foreign objects

- Keys, coins, foil, or a metal phone plate on the surface above an active
  coil can heat up fast (induction). Qi modules have foreign-object
  detection (FOD); use a module that implements it, and don't defeat it.
- The search only enables the coil in short probe pulses until a valid
  receiver answers — keep it that way. Don't "just leave the coil on".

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

## Phones and people

- Only charge devices designed for Qi. Remove metal plates/magnetic mounts
  from the phone back unless they're Qi/MagSafe-rated and centred.
- This is an uncertified hobby build. Don't leave it charging unattended
  overnight until it has a long, boring track record of behaving.
- Pacemakers/implants: follow the same guidance as any Qi charger —
  keep distance from the active coil area.
