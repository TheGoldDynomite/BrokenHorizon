# What both players heard in First Light

**31 December 2026 · UE 5.9.0 CL 61469031 · Windows**

Two game windows at 1280 × 720, one editor process and separate audio
devices. The [listening procedure](../EDITOR_HANDOFF.md#listen-to-first-light)
uses the [locally licensed clips](FirstLight_Fab.md#fit-the-sound-cues).
The chase, firing and door captures used staged positions. Timing and
counts came from Enhanced Input, server and client properties, the game
log and stereo WAV captures of the internal master submix.

## The last round

A guest held fire until empty twice. The server counted 30 shots both
times. The guest presented 29. A 27-round magazine produced 26 cues.
When the next server magazine arrived before a local timer, the client
subtracted that round again. In one sample the HUD showed zero with one
round still present on both the server and the guest.

`UBHWeaponComponent` now counts down the local burst independently.
The display uses the lower count. Once the trigger has emptied the local
magazine, a trailing update of two or one cannot refill it mid-burst.
Releasing the trigger or cancelling still restores the confirmed count.
There is no change to server damage, fire rate or ammunition costs.

## Repetition after the correction

Each row is one continuous hold at staging followed by one fresh press
on empty. The packet delay is a requested outgoing delay on each local
world using `NetEmulation.PktLag`. `NetEmulation.Off` cleared it between
cases. Simulation does not establish an internet round-trip time.

| Hosting | Shooter | Added delay each way | View 1 shots | View 2 shots | Ammo observations | Peak levels in dBFS, views 1 and 2 |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Listen | Guest | 0 ms | 30 | 30 | 64 | −9.9 / −5.9 |
| Listen | Guest | 75 ms | 30 | 30 | 55 | −9.9 / −9.7 |
| Listen | Guest | 125 ms | 30 | 30 | 82 | −9.9 / −9.8 |
| Listen | Host | 0 ms | 30 | 30 | 30 | −9.8 / −9.2 |
| Dedicated PIE | Client 2 | 0 ms | 30 | 30 | 40 | −5.5 / −9.8 |
| Dedicated PIE | Client 2 | 75 ms | 30 | 30 | 56 | −9.5 / −9.7 |
| Dedicated PIE | Client 2 | 125 ms | 30 | 30 | 77 | −8.3 / −10.0 |
| Dedicated PIE | Client 1 | 0 ms | 30 | 30 | 37 | −9.9 / −9.5 |

Both views submitted one reflection for each shot. Each of the three
muzzle reports played ten times per magazine. Only the shooter received
the empty click. All 240 server rounds were accounted for in both
views. No client sample increased in the 441 recorded changes of
server magazine, replicated magazine or displayed value. The dedicated
server submitted no sound events.

## Reload, Security and the patrol

- The assault reload targets the magazine poses at 14%, 35% and 62%
  of the animation, allowing for each clip's lead-in. On a full reload the
  stages played once per view. A hit and a fresh trigger press each
  stopped the sequence after removal. Double-tapping R replaced the
  tactical reload with the faster reload. The game discarded 27
  rounds, filled the magazine with 30 and moved reserve from 87 to 57.
- At Security both views received the refusal before the guest picked
  up the card and the release when the host used it. The guest swung
  the door back. The closing latch triggered 0.85 s after that input,
  within three degrees of closed on the server. Reopening used the
  lighter click. The denial now directs players to 01 Admin.
- The three guards used their muzzle locations. The roof gun played
  outdoors from about 2.37 m above map zero. With a player close to
  the crossing and the other back at staging, the master mixes peaked
  at −13.7 and −32.4 dBFS respectively. Other sounds in the mix
  prevent treating the difference as an isolated attenuation test.

## Reduced volume and limits

The same three shots and tactical reload produced all nine cue events
in both views at 80% and 20% game volume. RMS fell from −33.5 to −45.5
dBFS in view 1 and from −34.5 to −46.4 dBFS in view 2. The game value
was restored. The ammo and reload text remained visible. The large
central tutorial obscured sight lines during this run.

Early recordings were silent because background windows were muted.
The final captures used separate PIE devices with the editor speaker
path suppressed during submix measurement. Staggered exports avoided
overlapping the Unreal WAV writer. No desktop or microphone recording
was used. Local evidence lives under `Saved/AlphaPlan-20261231` in
`Fab49.json`, `SndCalibration.json`, `SndAmmoBefore.json` and
`SndAmmoFinal.json`. Raw audio remains local.

A trace counts cue requests. A non-silent mix verifies output but cannot
prove every word or sound was distinguishable. The mounted weapon still
uses a transposed rifle sample. Two people need to judge identification,
direction and comfort, including treatment feedback, on separate PCs.
The network cases used controlled delay with no injected packet loss.
