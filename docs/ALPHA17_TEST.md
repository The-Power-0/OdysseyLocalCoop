# Alpha 17 ownership diagnostic candidate

Use game revision 1.4.1 with only this mod enabled. Back up the save and retain
the previous mod ZIP. Do not install two versions simultaneously.

## Default regression checks

- Collect a regular 3D Moon as P1, then P2. Check the collector animation,
  bystander movement, camera, Moon count (exactly one) and resumption of control.
- Repeat for a story Moon and after a stage transition. Check prior health,
  capture, recovery, door, wardrobe and teleport behavior.
- Look for MOON-ROUTE messages; a selected P2 line is evidence of the lookup,
  not proof the visual animation succeeded. A signature mismatch leaves native
  direct calls unchanged.

## Opt-in native power-up discovery

With the game closed, edit romfs/OCoop/settings.ini:

    debug.story_ownership=1
    debug.wardrobe=1
    debug.menu.enabled=0

In separate reproductions, press D-pad Up immediately before each action.
A marker lasts up to 300 P1 control ticks; it logs bounded native holder
queries and unique caller/state pairs without changing player state.

1. P1 collects a Rocket Flower; P2 stays nearby.
2. P2 collects one; P1 stays nearby.
3. Alternate collectors on consecutive flowers. Expected eventual behavior:
   both active players receive one native boost per accepted flower, and boosts
   stack normally for both. No synthetic duplicate pickup or score.
4. In Cloud Kingdom, mark P1 and P2 separately immediately before striking and
   acquiring Bowser's white boxing-glove hat. Expected eventual behavior:
   either slot can acquire/attack; the native boss hat remains a single object.

Record the actual result, collector, and log. A POWERUP-PROBE player=0 line
means a non-player or unrecognized actor, not P1. player=1/2 identify watched
P1/P2. These diagnostics do not implement Rocket Flower or boss hat changes.
Restore the two debug settings to 0 for normal play.

## Crash comparison

The reported latest log ended with GPU stall, syncpoint timeout, and Vulkan
ErrorDeviceLost. The previous log ended with normal termination. No causal
link to the mod has been established. Repeat the same route with one variable
changed at a time (e.g. Vulkan backend threading off, or OpenGL if available).
Record the settings and log; do not change save progression solely for this.
