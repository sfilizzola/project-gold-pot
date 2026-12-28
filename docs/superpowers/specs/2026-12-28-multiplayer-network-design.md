# Design: 1v1 multiplayer and network infrastructure

Date: 2026-12-28. Status: **approved by the owner** (2026-12-28). Items marked *(my call)* were not discussed with the owner.

## Intent

Two people play the existing Team-against-Team match against each other over the internet, sold on Steam. It should feel like a competitive real-time game (the owner named Dota): responsive, little data, and fair.

Casual play ships first. Ranked play on rented servers comes later and must not require rewriting the game.

## Goals

- 1v1, real time, on Steam. Traffic goes through Steam Datagram Relay, so players never learn each other's IP address.
- No monthly server bill at launch: one player's machine hosts.
- A guest's machine never receives an enemy it cannot see, so a map hack on the guest side shows nothing.
- The lead figure of the Group you control responds on your screen at once, at any ping. Its other figures are moved by the host and trail by about a round trip (standard Unreal behaviour, accepted by the owner 2026-12-28).
- Playable at 150 ms round trip with 1% packet loss *(my call)*.
- Host to guest under 20 KB/s averaged over a match, under 40 KB/s in the worst second *(my call)*.
- The same build still plays alone (random enemy, sandbox, later the computer opponent) through the same code, as a host with no guest.

## Not in this design

Ranked play, matchmaking by skill, rented servers, anti-cheat software, host migration, reconnecting beyond the guest's 60 seconds, spectators, replays, chat or voice, more than two players, consoles.

## Anti-goals

- A separate networked version of the rules beside the single-player one.
- Sending hidden information and merely not drawing it.

## Constraints

- Unreal 5.9, one C++ module. Gameplay has no network code today.
- Up to 8 Groups a side, up to 4 figures a Group: at most 64 figures.
- The host can cheat (the host's machine holds everything) and has no lag. Accepted for casual play.
- The owner develops on macOS. A Windows build needs a Windows machine; Unreal does not cross-compile it from macOS.
- Test hardware: the owner's Mac, a Windows PC, and friends who can help test.
- A paid Steam app ID (Steam Direct fee) is needed before release. Test with Valve's ID 480 until then.
- Rented (dedicated) servers later need Unreal built from source.

## Approaches

**Who runs the match** (owner picked 3):

1. Player hosts, for good. Free, but the host is favoured and ranked play is not credible.
2. Rented servers from launch. Fair, but a monthly bill and matchmaking before there are players.
3. **Player hosts first, rented servers for ranked later.** Early matches are only as honest as the host.

**How the machines stay in step** (owner picked A):

- **A. Unreal replication with one authority.** Chosen. Fair against the guest, moves to rented servers, uses the engine's movement prediction. Sends an update per figure.
- B. As A, but send Group state and place figures locally. Less data, more code of our own, and figures could differ between screens where cover depends on the exact spot. Kept as the fallback if A misses the data budget.
- C. Lockstep (send only commands). Least data, but movement, paths and combat must give identical results on both machines, either player can map-hack, and input waits for the other side.

## Design

### Authority

The host decides everything that affects the outcome: map seed, Team legality, placement, orders, movement, paths, sight, damage, result. The guest sends requests (Team, layout, orders, movement input, give up) and the host rejects any that are illegal: wrong side, unknown Group, over budget, outside the start area.

### Sides

Today the local player is assumed to be side 0, and the orders, rosters, battle, sight and match components all sit on that player's controller. They move to where the host owns both sides, each player gets a side, and every "side 0" becomes "my side". The screens, camera, selection and input stay on the controller. This step has no networking in it and the game plays as before when it is done.

### What each machine receives

| Data | Who gets it |
| --- | --- |
| Map seed | Both; each builds the map itself |
| Own Team, Groups, orders, health, state | That player only |
| Enemy figures | Only while seen (the existing per-figure seen flag), with their Group's type and health |
| Last-seen markers, scout sightings, alerts | The player they belong to, decided by the host |
| Enemy Army | Both, at arranging |
| Enemy Team and layout | Never, until seen |
| Phase, quiet-spell reveal, result | Both |

A figure that stops being seen is removed from the guest's machine, not hidden. Anything else that could betray an unseen enemy (shots, sounds, animation events, route blocking, counts) must come only from figures that machine has.

Each machine works out its own greyed minimap ground from its own Groups. Forecasts and order previews are computed locally from what the machine has; the host's answer wins.

### Movement and lag

- The controlled Group's lead figure uses Unreal's character movement prediction. Speed limits (slow ground, slowest member) must match on both machines, or the guest will be pulled back.
- Every other figure is moved by the host and smoothed on the guest.
- Switching to another Group waits one round trip, because the host decides possession. The camera starts moving at once *(my call)*.
- Orders take one round trip. The guest shows the order marker at once and drops it if the host refuses *(my call)*.
- Blows are resolved by the host only, against the host's positions. No lag rewinding: combat ticks once a second, so it is not worth it *(my call)*.

### Map check

Both machines build the map from the seed. They compare a checksum of the plan before arranging and abort with a message if it differs.

### Steam

- Net driver: SteamSockets, with plain IP as the fallback for local testing.
- Force relayed connections. Steam may otherwise connect the two players directly and expose their IP addresses, and UE's SteamSockets plugin appears to set no option against it (verify). Stage 3 checks the connection is relayed.
- Lobby: friends only at launch (owner, 2026-12-28): host a game and invite a Steam friend. No public lobby list or "Find match".
- The lobby carries the game version; a mismatch is refused with a message.
- Launch platform: Windows only (owner, 2026-12-28). macOS builds are for development.

### Match flow

Lobby, then each player picks an Army (mirrors allowed) and builds a Team, then both arrange (90 s limit, then the layout as it stands), then the match, then result with Rematch (both must accept) or leave. *(my call, including the time limit)*

Versus maps stay random (owner, 2026-12-28, for now). On the result screen the players choose the rematch: the same map with ends swapped, or a new map. If they differ, ends are swapped; a new map needs both. Swapping ends means the two players exchange sides *(my call)*. In the swapped game both keep their Army and Team and may arrange differently; a new map returns both to the Army choice and team builder (owner, 2026-12-28). Point-symmetric maps are to be decided later.

The match menu does not pause, as today. If the guest drops, the match pauses up to 60 seconds for them to rejoin, then ends with no result. If the host drops, it ends at once with no result (owner, 2026-12-28). Rejoining is built in stage 3.

## Order of work

Each stage gets its own plan and ends playable. Stage 2 is tested with two instances on the Windows PC, then with a friend's Windows PC; Mac with Windows is not required to pass. Stage 2 therefore produces a plain Windows build (no Steam) that a friend can run without Unreal or a compiler (owner, 2026-12-28). A friend elsewhere joins over a virtual private network such as Tailscale, with no code for it (owner, 2026-12-28). The main menu has Host and Join buttons, Join with a box for the address (owner, 2026-12-28). The Host's waiting screen lists this machine's addresses and has Cancel. Join remembers the last address, shows that it is connecting, and returns to the box saying the host could not be reached or is already in a match. The address is typed with mouse and keyboard only (owner, 2026-12-29). Building the Team has no time limit and shows that the other player is being waited for; arranging keeps the 90 s limit, with a countdown and a sign that the other player is ready (owner, 2026-12-29). Neither player chooses the map: a random one is picked when the Guest joins and both see the same preview (owner, 2026-12-29). When the other player leaves or drops, the one remaining is told there is no result: the Host then waits for a Guest again, the Guest is back at the main menu. Giving up is a loss and leads to the result screen (owner, 2026-12-29). Stage 3 is tested with friends.

1. **Separate the sides.** No networking. Passes when all existing tests pass and a solo match plays as before.
2. **Two players on a local network.** Replication, withholding, arranging, result. Passes when: two machines finish a match; an automated test shows an unseen enemy is absent on the guest; with 150 ms and 1% loss simulated the guest's own movement does not visibly snap; measured traffic is within budget (if not, do approach B).
3. **Steam.** Lobby, invite, relay, packaged Windows build. Passes when two accounts on two different home networks finish a match.
4. **Later, separate design:** rented servers, ranked, matchmaking.

Order (owner, 2026-12-28): stage 1, then the computer opponent, then stages 2 and 3.

## Left to the builder

Class layout, replication method (plain relevancy should do for 64 figures), Online Subsystem versus Online Services, update rates, screen design for the lobby.
