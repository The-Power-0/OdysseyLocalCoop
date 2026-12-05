## Two-player Crazy Cap

- Either player can open a shop or wardrobe. The controller that opened the menu handles browsing, confirmation and cancellation.
- P2 starts with the Luigi cap and outfit. Wardrobe previews, equipped markers and shop **Wear now** follow P2’s selections independently of P1.
- P2’s equipment persists across reloads. New wardrobe records use the emulated SD card to avoid a crash during repeated outfit changes. Existing records in the game save remain readable.

**Tested on Super Mario Odyssey 1.4.1 in Ryujinx.** The two-player gameplay checklist passed, including shop pricing, equipment ownership and save persistence. The follow-up check passed after two consecutive P2 hat changes and a reload.

**Install or upgrade** by replacing the installed `OdysseyTogether` folder with the one from the Ryujinx ZIP. Keep both `exefs` and `romfs`. Crazy Cap is enabled by default.
