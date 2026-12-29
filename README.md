# SaddleGear · GTA VI Motorcycle Stash & Outfits

[**Download v1.0.1 (ZIP)**](https://github.com/banane-dev/GTA6-SaddleGear-Motorcycle-Stash/releases/download/v1.0.1/SaddleGear-1.0.1-VODKA.zip) · [ASI only](https://github.com/banane-dev/GTA6-SaddleGear-Motorcycle-Stash/releases/download/v1.0.1/SaddleGear.asi) · [Release notes](https://github.com/banane-dev/GTA6-SaddleGear-Motorcycle-Stash/releases/tag/v1.0.1)

[Install v1.0.1](#install) · [Controls](#controls) · [Screenshots](#in-game-screenshots) · [Settings](#settings) · [Keeping your bags](#keeping-your-bags) · [Deutsch](docs/Deutsch.md) · [Français](docs/Francais.md)

![Motorcycle stash bag, $2,000 pickup prompt and a marker above the parked bike](assets/SaddleGear-Cover.jpg)

**Stash cash and loot on your motorcycle in GTA 6 Story Mode.** Start with two bag slots or set `StashSize` to 4, 6, 8 or 10. Walk up to the tail to load or collect a bag. On a bike registered to Jason or Lucia, you can also change outfits with the original loadout wheel and check the value of your haul on the pause map.

## Install

**GTA VI Story Mode 1.0.2.1** on Windows x64 (build 1794606036). Single-player only. Use one ViceHook provider.

1. Make a separate manual save. Empty any bags held by other motorcycle storage mods, then close the game and disable those mods, including BikeStash. Extract the ZIP.
2. Copy `SaddleGear.asi`, `SaddleGear.ini` and `Localization\SaddleGear` together into **one** folder.
   - **VISE with its ViceHook bridge** — use `plugins` beside the runner EXE. This includes VODKA Continued with VISE. LarpMoreBetter usually uses `bin\plugins`.
   - **Standalone ViceHook** on VODKA, larp or another compatible runner — enable native mods and use the active `mods` folder containing `ViceHook.dll`.
3. Keep your existing INI when updating. Merge the Localization folders. Restart the game and load Story Mode. Stand behind your parked motorcycle in free roam. Look for the bag prompt. AutoStash is optional.

**Load error 1114 or 126?** Check that the selected loader provides ViceHook and that there is only one copy of this ASI. Check `Vise.log` for VISE or `ViceHook.log` for standalone ViceHook after restarting.

Back up `SaddleGear.bags` with your saves. Older installations may keep it beside `ViceHook.dll`. Empty bikes before reducing slots or uninstalling. Empty unregistered bikes before leaving or reloading. If two copies exist, the mod leaves both untouched. Back up both and keep only the one that matches your save in the active folders.

**ASI only** gives you the identical plugin with English and German warning text built in. It creates `SaddleGear.ini` on the first supported start if the file is missing. The ZIP includes the INI, all 18 language files, [installation guide](docs/INSTALL.txt) and licence notices. The source archives are for developers.

## Controls

Park outside, leave the driver's seat empty and stand directly behind the bike. Follow the on-screen prompts. These are the default Xbox controls.

| Action | What to do |
| --- | --- |
| Store a bag | Carry it to the tail and press **X** at the stash prompt. |
| Inspect or retrieve a bag | Open the list with **X** when prompted. Select a bag and press **A** to take it or **B** to go back. |
| Change outfits | At your **registered** motorcycle, hold **LB** and press **RB** for **Items**. Select the hanger at the lower right, then use **LT** or **RT** to cycle through outfits. |

Save outfits for vehicle use at a wardrobe first. Hats, masks and glasses have separate slots. The wheel also works on an empty registered bike. If you have nothing to stow and the bike is empty, the game may only offer the loadout action.

[View the illustrated controls guide](assets/SaddleGear-Guide.jpg)

## In-game screenshots

[![A duffel on the left of the rear seat with the Take Stash Bag prompt and $2,000 in marked bills](assets/screenshots/SaddleGear-Stash-Bag.jpg)](assets/screenshots/SaddleGear-Stash-Bag.jpg)

The bag panel shows the selected bag’s contents. Here, **A** takes the bag with **$2,000 in marked bills**. The capacity bar belongs to that bag. `StashSize` controls how many bags the bike can hold.

| Choosing a bag | Finding the motorcycle |
| --- | --- |
| [![German selection list with two rows and the $2,540 bag selected](assets/screenshots/SaddleGear-Bag-List.jpg)](assets/screenshots/SaddleGear-Bag-List.jpg) | [![Turquoise motorcycle and bag marker above the parked bike](assets/screenshots/SaddleGear-Bike-Marker.jpg)](assets/screenshots/SaddleGear-Bike-Marker.jpg) |
| The highlighted bag has \$540 in jewelry and \$2,000 in marked bills. A zero value alone does not prove a bag is empty. | The turquoise bag symbol sits next to the motorcycle icon above the parked bike. |

These player captures show the bag UI and world marker.

## Settings

Close the game, edit [`SaddleGear.ini`](src/SaddleGear.ini) under `[SaddleGear]` and restart the game fully. The startup line in `Vise.log` or `ViceHook.log` reports the selected slot count. Missing or invalid numeric settings use their own defaults. For switches, `1` is on and `0` is off.

| Setting | Default | What it changes |
| --- | --- | --- |
| `StashSize` | `2` | Choose **2, 4, 6, 8 or 10** bag slots per bike. Each bag keeps its original capacity. |
| `AutoPack` | `1` | Combine compatible loot on the same bike. |
| `PackDelayMs` | `1500` | Wait for a stable inventory before starting a packing or cleanup pass. Accepts 500–10000 milliseconds. |
| `RemoveEmptyBags` | `1` | Try to release verified empty bags, even with automatic packing off. |
| `ShowBags` | `1` | Display up to two rear duffels. Hiding them keeps the inventory accessible. |
| `ItemsWheel` | `1` | Enable the Items page of the LB wheel at a registered bike. |
| `ShowBagIcons` | `1` | Show a bag on the motorcycle marker and in Scooter Bros. |
| `ShowStashValue` | `1` | Show the maximum value of the loot on the pause map. |
| `KeepParked` | `1` | Temporarily keep up to four loaded unregistered bikes in this session. |
| `Language` | `Auto` | Follow the game for five storage warnings or set a language code such as `fr`. Inventory prompts use the game’s language. |

For **six slots and manual packing**, change the existing lines to `StashSize=6` and `AutoPack=0`. Set `RemoveEmptyBags=0` as well to disable SaddleGear’s cleanup requests. A separate AutoStash installation has its own settings.

> [!IMPORTANT]
> **Before reducing the size**, back up your saves and `SaddleGear.bags`. Unload the affected registered bikes in each save first. If a saved bag occupies a higher slot, SaddleGear keeps the snapshot and skips storage access on that bike. Set `StashSize=10`, restart fully, load the matching save and unload the bags before reducing the size again.

## How storage works

### Where did the other bag go?

With automatic packing on, SaddleGear moves whole items from lighter bags into fuller ones on the same motorcycle. It checks each result twice. Anything that does not fit stays in its original bag. Give it a few seconds at the tail or while riding. A verified empty bag can be removed to free its slot. If the game refuses removal, the slot stays occupied.

Up to two filled bags appear beside the rear seat, even with ten slots enabled. They shift back for a passenger and may take a moment to appear. **Check the inventory for the actual contents.**

### Find your bike and check the value

On a registered bike, a bag icon replaces the rider's initial on the existing map marker and matching Scooter Bros phone entry. Empty the bike to restore the previous icon. Ambiguous map pins and repair or impound warnings are left alone.

Select your motorcycle on the **pause map** to see **Max stash value** in the game's language. It adds up the best listed cash offer for each item across all bags on that bike. An individual buyer may offer less. The row stays hidden at zero and can be unavailable if registration is unclear, the display cache is full or a vehicle or story alert takes priority.

## Keeping your bags

| Bike | What to expect |
| --- | --- |
| Registered | Back up `SaddleGear.bags` with your saves. SaddleGear matches the bike, story inventory and in-game time to a stored snapshot. Allow a few seconds after a change before saving. An older save or a different inventory can prevent a match. |
| Unregistered | Storage lasts only in the current world. Up to four loaded bikes can be held temporarily. Unload before leaving, using a garage or reloading. A wreck can cost you the contents. |

> [!IMPORTANT]
> If a transfer or restore warning appears, inspect all slots and `Vise.log` or `ViceHook.log` **before saving**. An unconfirmed transfer stops automatic packing. There is no automatic retry or rollback. Avoid plugin reloads during transfers.

SaddleGear uses the game's inventory transactions and writes its own bag file. Items the game saves can persist. Retrieve bags before selling their contents.

## Compatibility and limits

- **Custom languages.** Copy `en.ini` in `Localization\SaddleGear`, translate the five values in UTF-8 and select the new file’s language code in the INI.
- **AutoStash is optional.** Keep both ASI filenames unchanged. If you see `Automatic packing ready with AutoStash reservations.` in the log, SaddleGear reserves the bike inventory during packing, even when you mount. With older versions, let packing finish before riding. Those versions handle the bike themselves while riding.
- **Fit** uses 19 model profiles and a generic position for other eligible motorcycles. Exhausts, body kits and cases can clip. Bicycles, stand-up electric scooters, mobility scooters and wheelchairs are excluded.

<details>
<summary>Motorcycles with individual fit profiles</summary>

Alvino V1, Aphid, Avarus, Carbon RS, Cliffhanger, Double-T, Enduro, Esskey, FCR 1000, Lectro, Manchez, Nightblade, Nimbe, Pulsebike, Ragno, Sanchez, SFB 1000, Sovereign 107 and Zombie Bobber.

</details>

## Troubleshooting and removal

- **No prompts?** Check the game build, the active line in the log, the driver's seat and your position. A conflicting storage class is left alone. Restart fully after changing plugins.
- **No Items page or bag icon?** Confirm the motorcycle is registered and check `ItemsWheel` and `ShowBagIcons`. Check the log for `LB loadout: Items page enabled` and `Motorcycle markers: rider initial filter active.` These features can be unavailable while storage still works. Allow time for the map or phone to refresh.
- **Updating?** Back up the bag file and keep your INI and translations. Replace the ASI with the game closed.
- **Uninstalling?** Retrieve all bags, wait for any transfer to finish, make a manual save and close the game. Remove `SaddleGear.asi`, `SaddleGear.ini` and only the `Localization\SaddleGear` subfolder. Keep the backup of `SaddleGear.bags` until you have checked your inventory.

## Build and verification

Run `build.cmd` from a clean checkout with Visual Studio 2022 C++ Build Tools, MSVC x64, the Windows SDK and Python 3.9+ on PATH. The script builds the plugin, runs the offline tests and produces the ZIP, ASI and `SHA256SUMS.txt` in `dist`. The packing headers, localization code and MinHook sources are included. Keep the test doubles in `build` out of your game.

With the optional Python package `pefile`, run `python tests\verify.py` after building to check the binary and archive.

## Credits

An independent single-player mod by **banane-dev**, adapted from [BikeStash 0.14.0 by matstar862](https://github.com/matstar862/BikeStash/tree/466b7775b06b8b43fdefec98471229b82e195517). Uses the [ViceHook interface](https://github.com/0x000NULL/vicehook), MinHook and the shared AutoStash packing logic. See [notices and credits](NOTICES.txt), [BikeStash licences](BIKESTASH-LICENSES.txt) and the [MinHook licence](vendor/minhook/LICENSE.txt).

The cover and guide use gameplay screenshots and AI-generated icons. Game files, VODKA and ViceHook are supplied separately.
