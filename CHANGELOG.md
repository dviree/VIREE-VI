# Changelog

What each release said when it came out.

## v2.0.145

- **Skip intro logos works beside the newest FGNG again** (the user's log and FGNG's status.txt). That FGNG only takes patches that name the game update they are made for, and ours named none, so it took none of them and they went in 45 s after the start, when the intro was over. Now each patch in the file for FGNG names its update, and both updates are in it, so a wrong answer of the console about the installed game does no harm either. The same goes for the other patches that want to be in from the start.

## v2.0.144

- **Page Car: every setting under Steering and grip, Engine and brakes and Comfort says more plainly what it does** (the user). "Indicators in Racing" is called Indicators: it never was for races. No setting works differently.

## v2.0.143

- **Partner Drive (Speed-up) is spelled Partner Drive (Sped-up)** (the user). The ELF and the patches do nothing else new.
- `LICENSE` (GPL-3.0), `THIRD_PARTY_NOTICES.md` and `LICENSES/`: every source with its licence. Corrected: Leonida Enhanced Edition and GTAVI CustomPatch state no licence of their own; our files said GPL-3.0.

## v2.0.142

- **The station on the car radio is called PHonK station** (the user), no longer VIREE VI: on the radio wheel, on the web page and in the notification.
- **Speed it up (Jason) is called Partner Drive (Speed-up)** (the user), on the web page, in the phone's menu (Partner), in notifications and in the log. It drives as before, and the settings keep their names in config.txt.

## v2.0.141

- **Manual save (test)**, page Game (the user: the last three manual slots by a timer; this is the first step). A button saves once to the first empty one of the manual slots 13, 14 and 15. The game's own autosave is asked for, and a small piece of code (`asm/saves.s`) starts its writing the way the game's save menu does it, for that one save only. A slot is empty only when the game's list says so and there is no file for it on the disk; else nothing is written. Not in a mission. It says when the game has written it and the file is there. The game's autosave and the five-minute one are as before.
- The timers (10, 30 and 60 minutes) come when a save made this way has been seen in the game's menu and loaded.
- Emulator and host tests pass. Not confirmed on a console.

## v2.0.140

- **The speed in km/h beside the minimap is on** (the user: "fixa så att jag ser km/h"). It came with v2.0.136, but off, and nothing said so. An older config.txt with `speedometer=0` is turned on once; turned off on the page Game after that, it stays off. Always km/h, whatever the game is set to.
- **Flee the Cops keeps to Race AI** (the user: "låt flee the cops ha kvar men med race ai"). When the car does not get away, or the game takes the task out of it, Race AI is asked for again with the other of its two styles, not the game's own flight or Speed it up (Jason). Only a car that never takes Race AI gets those.
- Host tests pass. Not confirmed on a console.

## v2.0.139

- **Races: Stick to ground, Slides less and asking for the car again over the start line are back for Race AI** (the user's choice, after they had been taken out in v2.0.138). The driving code is v2.0.137's again. Nothing else changed; Flee the Cops still has Race AI.
- **Auto Drive no longer flees from the police by itself** (the user: "ta bort police grejen från drive"): in the log every Drive to Waypoint with stars turned into a flight at once and never went to the waypoint. Now it goes on to the waypoint. `police_evasion` is always 0, also with a 1 in an old config.txt. **Flee the Cops** stays as a button. "Read the police" moved from the page Drive to Log.
- Host tests pass. Not confirmed on a console.

## v2.0.138

- **Race AI in a race drives as it did when it won, in v2.0.128** (the user: "hämta rival ai koden"). Compared line by line; what had come onto the car since is off while it drives a race: Stick to ground, Slides less (did nothing in v2.0.128, works since v2.0.130) and asking for the car again over the start line (v2.0.135; now our own driver has it for 5 s there again). On the road, and when you drive, the first two work as before.
- Kept, as they do not change how it drives: the course is not read backwards, and our own driver that stands for 8 s gives the car back.
- The car's cheats stay off until they are turned on, in races too: in the log where it won, Acceleration and Speed were at Max.
- Host tests pass. Not confirmed on a console.

## v2.0.137

- **Remove all cheats** (the user), a button under the car's cheats on the page Car: everything in `CHEATS` goes off at once, Max Performance too (`/api/car?c=nocheats`). The driving helps, and armour that is fitted, stay.
- Host tests pass.

## v2.0.136

- **Speedometer beside the minimap** (the user: "minimalist speedometer"; `speedometer`, page Game, off by default), after gta-vi-minimap-speedometer by nvianin (MIT): the game's own altimeter shows the speed in anything that is no aircraft, km/h or mph as the game is set. A small piece of code (`asm/speed.s`) in the game's update of the minimap writes the text on the game's own thread; the ELF asks for the speed (the driving helps know it already) and looks for the arrow beside the number, which is hidden when it is found. When the ELF says nothing more, the altimeter goes back to the game by itself.
- Emulator and host tests pass. Not confirmed on a console.

## v2.0.135

- **Max Performance is back, on the page Race** (the user), off by default like the car's other cheats (`max_performance`, one of `CHEATS`). It counts over the settings under Car and leaves them as they are. In the phone the six Max rows say Max with it; one of them turned off turns Max Performance off and keeps the other five.
- **Race AI keeps the car over the start line** (the user: "varför vinner inte rival ai"): in the logs the game took the task out of the car 5 to 8 s into nearly every rolling start (task 0x224), and our own driver, who knew no road ahead yet, had it for 5 s: from 160 to 70 km/h and into the others. Now the rivals' driving is asked for again at once and every 800 ms for 5 s (`gr_back`), and only then our own driver gets it.
- **Our own driver that stands for 8 s in a race gives the car to Race AI** (the log: 15 s between other cars).
- **What was learned of a course is used** (the user: "kan inte autodrive lära sig av race ai"): a course that the player or Race AI drove in this car was learned to 100 %, but only AutoDrive V and Race used it; now whoever of our own drivers has the car.
- Host tests pass. Not confirmed on a console.

## v2.0.134

- **Radio: playlists and shuffle** (the user: "fixa radion du missade mycket"): every folder is a playlist, picked on the page Radio (or in VI Radio, FruitBasket port12); each keeps its place. The player could do that all along (`folder k`, `folders.txt`), nothing asked for it. `radio_shuffle` (on; an older config.txt takes it from the player's radio.txt): changing it starts the player anew. `/api/lists`, `/api/radio?list=`, `c=nextlist|prevlist`, `shuffle=`. Not confirmed on a console.
- **FGNG's QR code and its tabs in the game's Settings are off** (the user; `fgng_hidden=1`, page Game): FGNG's own `web_qr=0` and `game_menu=0`, written before a game starts. Its web page (port 8111) stays. Turned off again it puts both back.
- **FGNG without its logo and name** (the user: "only its function"): `FGNG_quiet.elf`, FGNG Community v1.0.0-lsfg4 with five small changes (`tools/fgng_quiet.py`, test `tests/emulate_fgng.py`): no logo after the loading screens, no banner at the start, none of its news as notifications; what goes wrong is still shown, under the name FrameGen. A payload of its own in Payload Manager, in place of FGNG Community.
- **Rival AI is called Race AI now** (the user). Its key in config.txt is still `rival`.

## v2.0.133

- **Flee the Cops drives with Rival AI** (the user: "vid flee the cops så vill jag att race ska användas"): the driving that the others in a race have, from one road away from the police to the next, whatever the driving type for the road is. When the car does not keep it, or it does not get away in 30 s, twice, the game's own flight and Speed it up (Jason) do it as before. Not confirmed on a console.
- **R1 and L1 go a page on and back in the phone's menu**, round at the ends.

## v2.0.132

- **Races: Rival AI is the only driver** (the user: "i race så ska vi bara ha rival ai"). The choice of a Race Driver is gone from the web page and the phone; a `race_driver` in config.txt is always 3. Our own driver still gets a standing car going, and Speed it up (Jason) takes over when the game does not give the car to the Rival AI four times.
- **Fixed: Rival AI was taken off while it led** (the user's log of v2.0.128, 17:23): started again in the middle of a race by a car that had spun, the course was read backwards, so the car seemed to leave it. The way it goes is told on the grid now and kept (`rc_knows`), and a car that is far from where it was looked for is looked for on the whole course (`rc_again`) before anybody loses it.
- That log also has Rival AI going from last to first against rivals set to Hard (17:24:01 to 17:24:40), with Acceleration and Speed at Max and Max Performance turned on on the way.

## v2.0.131

- **The car's cheats are off until they are turned on** (the user's wish): Strength was on from the start and is off now. A config.txt from before gets all of them turned off once (acceleration, speed, both kinds of handling, brakes, strength, tyres, unlimited nitrous); what is turned on after that stays on.

## v2.0.130

- **Max Performance is gone** (the user: "ta bort Max performance jag krockar hela tiden"), from the web page and, as Max Everything, from the phone menu. A `max_performance` in an old config.txt does nothing. Each setting of its own is still there.
- **The web page in order** (the user's wish): the pages are now Drive, Race, Car, Cheats, World, Game, Radio and Log, and it opens on Drive. What the car can cheat with (acceleration, speed, handling, brakes, unlimited nitrous, strength, tyres, armour) stands under Cheats on the page Car; money and the character's levels have the page Cheats. Weather is called World and Patches Game, in groups. No setting is gone or has another name.
- **Rival AI as a driving type** (the user: "kan vi ha den som autodrive? Jag vill testa den"): to the waypoint with the rivals' own driving (task 0x1df), by the function that takes a goal. First with Jason's style, which has the GPS route in it, then with the rivals' own; when neither holds or gets closer within 20 s of driving, Speed it up (Jason) for the rest of that drive. Near the waypoint Jason's driver brakes for it, as the rivals' driving has one speed. "Drive around" is Jason's. A test: whether that driving follows roads without a race isn't known.
- **Rival AI in a race works on a console** (the user's log of v2.0.128): in the car (way 0) from the grid to the end, from last to first in 28 s. What was lost only at the end of the race no longer changes the way for the next one.
- **Steering lock, Slide grip and Slides less did nothing in v2.0.128 and v2.0.129** (the log: "this vehicle has no such record" for every car): the block of the car that tools/match_builds.py pointed at is another one. Every block of the car is looked through now for the one with the handling in its list, and the log says what they hold when none has it.

## v2.0.129

- **Stick to ground** (`payload/own/stick.h`; `stick_to_ground`, Light by default): the car is pressed down where the road falls away under it, and for a moment after its wheels came off (0.35 or 0.6 s, not once it falls). Nothing on an even road. For the player, for Jason and the game's other drivers (`hs.sticks` in helps.h) and for our own driver (driver.cpp). In the test at 180 km/h: over a wide crest it stays on the road; over a sharp one it goes two thirds as high with Light, half with Strong, and lands softer. Our own; not how Leonida Menu does it.
- **The car slides less at speed** (the user: it slides a lot when driving fast, and is hard to steer). Their logs have the engine power at x5: traction and stability control took a share of the x5, so more than the car's own was left in the middle of a bend. Now the added part goes away the harder the car turns (3 to 9 m/s2 across) and the more it slides (2 to 7 degrees), and comes back straight on (`hs_takes`, `hs.more`). The car's own power is never touched by it.
- **Slides less** (`auto_slide_grip`, on) is for the player too, and stands on the page Car.

## v2.0.128

- **Steering Lock and Slide Grip** (`payload/handling.h`; after what Leonida Menu changes, none of its code): the wheels' lock x0.75, x1.25 or x1.5, and what a sliding tyre still holds x1.25, x1.5 or x2. Written into the vehicle's own handling record (kind 0x0a20e5b0, found by the user's run of `tools/match_builds.py`), only when its numbers fit together (the lock and one divided by it), and put back when it is turned off, at another vehicle and when the ELF ends. The lock only while the player drives.
- **Auto Drive slides less** (`auto_slide_grip`, on; the user: "funktioner som förbättrar våran ai"): slide grip x1.5 for every driver, on the road and in races.
- The log says what the car's record has (tyre grip, brakes), as a first step to a driver that plans with the real numbers.

## v2.0.127

- **Leonida, a third driving type** (the user's wish: Leonida Menu v0.7.1's Auto-drive as another way to drive). Read in its ELF: it calls the game's TASK_VEHICLE_DRIVE_TO_DESTINATION (0xEBCABA7C80DBE5F2: driver, vehicle, place, 50 m/s, style 0x104083, 1, 10, 10, 0, 0). `payload/leon.h` makes the same call; the function is looked up by its id in the running game. None of its code is used. Speed (80 to 432 km/h) and style (by the rules, hurried, as Jason) on the page Car, nitrous on straights as a switch of its own. Helped loose when it stands; when it does not get off three times, or the function is not there, the usual way to the waypoint with the same style. In races the Race Driver drives as before.
- `asm/calls.s`: with +40 = 1 the arguments +50 and +58 are 10 and 0 (that call has 13).
- **Unlimited Nitrous** (`unlimited_nitrous`, off by default; as Kerosene has it, MIT): fits the game's nitrous to a vehicle that has none and keeps it full; what it gave is taken back when it is turned off or the vehicle is left.
- `tools/match_builds.py`: `NAME=@RVA` looks for code, too (for the steering lock).

## v2.0.126

- **Rival AI, a fourth race driver** (the user's wish): the driving that the others in a race have (task 0x1df), on the player's car, with style 0 as theirs. `tools/find_race_task.py`, run by the user on their own eboot, found the two script functions that make it: 0x1F53806E0A62C08E puts it in the car, 0xCAB5B4FC7CB24446 gives it to the driver with a goal. The first is tried first; when it does not hold, stands still or leaves the course, the other; after four, Speed it up's for the rest of that race (`gr_*` in `payload/racers.h`). More car under him as in Speed it up Race. Both functions are called only where they are known to be. Whether the game lets the player's car keep it isn't known.

## v2.0.125

- **An update no longer looks like a crash** (log of v2.0.124: "the last run did NOT end cleanly" after every update, though the older ELF had ended as it should): the new ELF put the log aside before the older one had written its last lines. Now the older one ends first (`lock_instance` before `ps5_log_open`).
- The log says who really drove when the car hit something (`ad_who`): it said "Speed it up (Jason)" while AutoDrive Race or Aggressive drove.

## v2.0.124

- **The car's five values** (the user's wish, after the stats that the game shows): rows Max Speed, Max Acceleration, Max Asphalt Handling, Max Off-Road Handling, Max Strength and Max Brakes in the phone menu, Max Performance is called Max Everything there. New setting `grip_offroad`: the same push as `grip`, where the game says that the car is not on a road (`HS_ONROAD`). Strength is `sturdy_vehicle` and `tyres_never_burst`. The bars that the game shows are not written.
- **Our own driver has it too** (log of v2.0.123: with Max Performance on it still reckoned with 19 m/s2, as built, and got no push at all): it is told (`g_own_grip`, `g_own_dirt`, `g_own_stops`), pushes the car itself with what it holds every frame (`Controls::press`), and plans with it (`Car::press`, `bendAt`): 30 % of the weight that is added is taken to be grip, and 4 m/s2 more brakes at Max. What it learns of a car with more grip is kept apart (`car_<model>_<grip>`). In the test 71.5 s instead of 77.4 round Beach Blast, and no wall when the push gives no grip at all.
- Speed it up (Jason): the help with his brakes knows the grip too, and leaves him more speed in bends.
- **Skip Trip** (the user: "glitched", v2.0.123; the log: no road known, down at the GPS line's end 1.1 s after the car came there): 2.5 s there now, and `cl_look` says four times where the car is, and puts it on the road again when it fell through.
- **The end of a race** (`rc_ended`): the game takes the car from Jason past the line, and our own driver took it for 5 s and stood still from 110 km/h. Left alone now.

## v2.0.123

- **Our own driver keeps off the verge in a race** (`Slice::verge`, `Weights::verge` in `payload/own/pilot.h`): in the user's log of v2.0.121 it went past slower cars 1.3 m over the road's edge at -1196, -60 (Little Cuba Run) and into a post, as in the log before. Driving beside the road cost a fifth of the usual when it was in a hurry. Now all that isn't road, but for where a practised racing line goes itself, costs its own share at speed while somebody is just ahead (alone on the course it uses the width as before). Outside races this goes for strips of up to 4.5 m between two parts of a road. Host test part 30 drives into the post with the code from before.
- **Nitrous**: our own driver put it out and lit it again every 0.4 s, as the car was faster than the plan knew it could be. It holds for half a second through that, and after it went out it waits 0.6 s. Jason lit it nine times in 1.7 s: the same, with 1 s.
- **Speed it up (Jason)** (`as_slows`, `payload/own/nitro.cpp`): the car is pushed back, 12 m/s2 at most, before somebody he would run into (more than 5 m/s2 of braking needed, straight ahead of him) and in front of a bend that takes more than nearly all of the car's grip. Nothing else of his driving is changed.
- **Fewer drivers** (the user's wish): `RP` has three rows (0 AutoDrive Race, 1 Aggressive, 2 Speed it up Race), `ad_pick` two types (`racing`, `partner`); an old config.txt gets AutoDrive Race and AutoDrive 2.0. AutoDrive Race and Aggressive have what Formula GTA had: 3 to 5 % more top speed, and on a practised line nothing slows them that was only seen from afar.
- **Speed it up Race** ("Speed" in the phone): Jason's driving with 10 % more top speed and pull, grip x2, the driver's ability and aggressiveness at 1, and without driving style bit 4, with which a car waits behind another before it goes round it (ViceHook's docs/DRIVING.md, given by the user).
- **After a crash** (`rc_lead`, `payload/race.h`): in the log of v2.0.122 Jason stood still through six tries to ask him again (27 s). When he stands for 0.7 s after a crash our own driver has the car until 50 km/h.
- **The edges of the practised courses** (`tools/race_lines.py`, `course::roomsOf`, `Slice::outside`): Formula GTA's tracks also have the road's width. At -1196, -28 on Little Cuba Run our driver was 2 to 5 m beside the road three times, as the ground looks like road there. With others who drive ahead it now costs twice what the verge does; past one who stands any way will do.
- **Pushes past** (`Planner::shove`): in a race, held for 5 s behind cars that stand all over the road (28 s if there is room beside them), it drives on at up to 4 m/s against him, for 6 s.
- **Grip** (`grip`) and **Top speed** (`top_speed`), engine power up to x5, and **Max Performance** (`max_performance`), after Kerosene (ACDevkit, MIT): grip presses the car down, (grip - 1) x 9.81 m/s2, full from 72 km/h, not in the air. Max Performance leaves the single settings as they are, so they count again when it is off; the armour that it fits stays on.
- **Notifications** when a setting of the car or the driving helps changes, half a second after the last change, all in one.

## v2.0.122

- **Race Driver** (`race_driver`, table `RP` in `payload/calls.h`): who drives a race is a setting of its own, on page Race and in the phone menu. The road's driving type (`autodrive_type`) no longer counts in a race, and changing another setting no longer changes the driver.
- **Aggressive** (`own_trip.craft` 4, `Planner::rough`): AutoDrive Race that goes up to 6 m/s faster than the one ahead when they touch, and minds a touch with somebody who drives the same way 25 times less. One that stands or comes towards it is as solid as ever.
- **Formula GTA** (craft 3; after pancakeofwallst's Formula GTA, GPL-3.0-or-later): AutoDrive Race on its practised lines, where what was only seen from afar (over 100 m) no longer slows it, and its Verstappen mode's extra: 5 % on the ovals, 4 % on the full loop, 3 % elsewhere, by MODIFY_VEHICLE_TOP_SPEED. There that fades in bends; here it is the same all the way round. The car is as built again when the drive ends.
- **Game Racer (Hard)**, a test (`payload/racers.h`): the game's own driving with ability, aggressiveness and racing 1 and the 10 % of Race Difficulty Hard. Which task the game's own racers have isn't known: it is read from the rivals and written to the log ("racers: car N"), and their style is taken over where the task is a known one.
- **Learns from the rivals** (`payload/own/ghost.h`): where they drive and how fast, kept for each course. An unknown bend is taken at up to 15 % more than thought where they were faster, and where our driver got stuck it goes their way the next time.
- **Motorcycles** (narrower than 1.2 m) are driven over by the types that also don't stop for people on foot, unless you ride one yourself.
- **The VI icon in the phone** stayed for up to 0.12 s over another app that was opened (reported by the user), and longer while that app moved in. It goes as soon as Cross is pressed on another app, or an app covers the home screen; it comes back after 0.7 s when nothing opened.
- Releases are built sooner: the same files are no longer tested three times on GitHub.

## v2.0.121

- **AutoDrive Race** (`racer`, AD_RACER, `own_trip.craft` 2): a fifth driving type. AutoDrive V with 15 % more of the grip and the brakes in its plans, half of the "last, so harder" drive at all times, and nitrous sooner (shorter straights, less speed to gain). In the simulator 77.4 s a lap in place of 80.8 on a practised course, 83.5 in place of 92.1 on one that it doesn't know.
- **Nitrous in every car**: the race car in the user's log of v2.0.119 (electric) got no nitrous at all, as the game says that it has none. Both our own driver and Speed it up (Jason) ask for it all the same now, look again every 5 s whether the car has some, and say in the log what came of it.
- **The start of a race**: what our driver tells the car is not held back by the countdown, so it drove into the car in front and lost about 8 s. With somebody standing less than 7 m in front it waits until they go, 9 s at most.
- The look for how fast the wheels turn stood no single odd value ("0 places fit" in that log). It takes 5 % of them now, and when it still finds nothing it logs what came nearest.

## v2.0.120

- **AutoDrive V learns the courses that it has no racing line for** (`payload/own/learned.h`): in a race the place across the road is kept every 4 m along the game's line, whoever drives (`payload/own/learn.cpp`, from the thread of the driving helps), and how far the road goes to both sides where our own driver sees it. Kept in `/data/viree_vi/course_N.bin`, up to 32 of them. Once 92 % of a course was driven, the next race on it with AutoDrive V goes along the line through the road that bends least, 3.4 m off its edges. Where only the player or Jason drove, the edges are not known, and the line is theirs, evened out.
- After it hit something the own driver waits 1.5 s in place of up to 9 behind what stands there (the user's log of v2.0.119: about 10 s behind the car that it had run into).

## v2.0.119

- **AutoDrive V feels its wheels** (`payload/own/wheels.h`, only in races): the game's list of the car's wheels is read (`own_wheels`, `payload/eyes.h`) and each tyre's radius. Where a wheel keeps how fast it turns is not known, so it is looked for while driving: the number that, times the radius, is the car's speed on every wheel when it rolls, and goes off with much gas or brakes. The place is kept (`wheel_turns` in the own driver's file) and checked all the time. Then, on every frame: a wheel more than 10 % too fast takes gas off, one more than 14 % too slow takes brakes off.
- With the wheels known, the 18 race courses are driven with 76 % of the grip and 72 % of the brakes, in place of 70 % and 65 %.

## v2.0.118

- **Auto drive in the cinematic camera, the fourth speed** (`payload/cine.h`): R2 after Speed 3 did start Speed it up (Jason), but the game leaves that camera when its own drive is switched off, and the next R2 then ended the drive as "you are driving" (logs of v2.0.101 and v2.0.114: on for 9 and 2 s). Now R2 does not end it; the stick, L2 or holding Circle does. A notification says when Speed 3 is reached.
- Launch control took the R2 and L2 that choose the speed there. It, the traction and stability control, the stronger brakes and Gearbox Sport now rest while the game's own auto drive has the car.
- The stick was lost in the look for the D-pad (`payload/trip.h`) and read as the brakes, also by Semi Auto Drive.

## v2.0.117

- **Driving type Follow** is back in the list (`autodrive_type=follow`): the driving flags and the racing mode Jason and Lucia have when they follow in a car of their own. New: in a race it follows the line on the map by itself (`payload/race.h`, `rc_follow`): the game's cruise task with the flag for the route on the map (0x4000000). That a mission's route counts too is after better-driving (sephirods, MIT). If it leaves the line by more than 25 m, Jason's driving follows it with a goal up to 3 km ahead; if that does too, it goes from point to point. A way that failed in two races is left out until the ELF is started again. In the log: "follow: ...". Our own driver drives it off the grid, as for Jason. Speed it up (Jason) itself is unchanged.
- **Gearbox: Sport** (`gearbox=1`, off by default; page Car, Driving help; `payload/overhaul.h`, `ov_sport`): each gear is held longer, the more throttle the higher the revs. Through the game's own function for the highest gear allowed (`0x06cc9b80`); a gear is let go when the revs no longer rise. Not while Auto Drive drives. In the log: "gearbox: sport: ...".

## v2.0.116

- **Add Money** (`payload/money.h`, newer game update; after OpenLeonidaMenu's `addMoney` by James St-Pierre, MIT): asks the game for its own deposit, on its script thread. Cash up to $100,000 and bank up to $300,000 at once, the bank up to the game's $2,000,000. Page Car (`/api/car?c=cash&n=100000`, `c=bank`), and the rows Add Cash and Add to Bank in the phone. The balance is read before and after, and both are in the log.
- `asm/eyes.s`: a plain function's third argument is 64 bits. Its lists are asked one at a time (`ey_lock`).

- **Race Assist and Race Advantage are gone** (ELF, web page, FruitBasket's VI Race), with their `race_assist...` and `race_advantage` lines in config.txt. Nitrous with Speed it up (Jason) stays (`own/nitro.cpp`).
- **Hard to steer**: Catch slides begins at 8 degrees instead of 5 and holds back while you steer into the turn; Steady start and Steady in corners rest while it pushes; Brake strength and Brake for bends slow the car against the way it goes instead of against its nose, which made slides bigger.
- **AutoDrive V** drives up to 15 % harder in bends when it is behind, most when it is last (`own.h` `g_own_chase`, `rubber.h` `nr_rank`). After a bump it goes on at once: only a crash that stops the car clears what is known of the road.
- **Speed it up (Jason)**: when the game doesn't take his driving at a race's start, our driver has the car for 5 s, not the cruise task that braked it.

## v2.0.115

- `autodrive_type=five` is **AutoDrive V**: in a race it learns the bends, attacks, defends and minds crests (racecraft.h). `racing` is **AutoDrive 2.0** again, without that. All below but the learning goes for both.
- **Race Difficulty**: the game's estimate of what a car can do is far off at a race's start (113 to 177 km/h, later 299 to 555 for the same race), so rivals were held to 70 to 110 km/h and the road was blocked. Now taken as 209 to 324 km/h: Easy is 130 to 200.
- **Speed it up (Jason) in a race**: at the start the game itself has the car for some seconds; his driving is asked for again after 5 s instead of the slow cruise task for the rest of the race.
- On a course with a practised racing line, nothing that seems to stand on the line itself is braked for (Airport Run: 14 km/h, then stuck), unless the car has just hit something.
- Bends are learned by 6 % a lap instead of 3, up to 120 % instead of 110. Simulator, Beach Blast: 83.6 s instead of 85.7 s a lap, no wall.

## v2.0.114

- AutoDrive 2.0 is called **AutoDrive V** in the phone, on the web page and in the log. `autodrive_type=racing` as before.

## v2.0.113

- **Drive to Waypoint in a race** goes along the race's course with both driving types, whatever mark is on the map, as long as the car is within 120 m of the course. Before, Speed it up (Jason) made for the mark (log of v2.0.112), and was not driven off from a stand either.
- **AutoDrive 2.0 in a race** (`payload/own/racecraft.h`): learns how fast each bend can be taken with this car, 80 to 110 % of what was thought: 3 % more after a bend that went as planned, 3 to 8 % less after running wide or into a wall. Kept per car and course. Less speed over a crest that a bend follows; up to 8 % more of the brakes to get past somebody at the next bend; the inside when somebody comes up from behind; gas off and then brakes when the car is about to be carried off the road.
- In our own simulator a lap of Beach Blast went from 87.6 to 85.7 s; among six others it gets as far as before, with 7 bumps instead of 9 in eight races.
- **Race Assist** learns the bends as well (82 to 106 %), from slides and a wheel at its end; off with `race_assist_learn=0`.

## v2.0.112

- **Traffic makes way** earlier: 5 s ahead (40 to 170 m) instead of 3 s (25 to 120 m); those that cross your way still brake at 3 s. Up to 16 cars at once, 10 of them far ones; one that is aside stays there up to 16 s.
- And faster: a car going your way gets 60 m/s and a sharper line until it is 1.7 m aside, then its own speed. Oncoming ones slow down as before.
- The answer after making the tile is in English.

## v2.0.111

- **Race Difficulty** (`race_difficulty`, page Race and Rivals in the phone, 1 = Easy by default): the others in a race may drive at most 50, 62, 80, 105 or 115 % of what their car is built for, with 25, 15, 5, 0 % less or 10 % more pull (MODIFY_VEHICLE_TOP_SPEED). Every level but Normal also turns the rubber banding off, with Fair Races off too. Their own values are back after the race.
- **Drive the race with Speed it up (Jason)**: the game's own driving never got a standing car going in a race (logs of v2.0.104 to v2.0.109: 10 to 20 s on the grid of Little Cuba Run, asked anew again and again), while our own driver left the same grid. So AutoDrive 2.0 drives it off and hands it over at 50 km/h, also when it has stood for 2.5 s later in the race. If it cannot, and the others drive off, the car gets the cruise task instead.
- **Skip Trip**: remembers where the GPS line ends and puts you there when the game knows no road, or shows no ground, near the waypoint (a log: three times at -637, 1944). The car also waits at the road that was found, so that its ground is loaded. The log says which of the two was missing.

## v2.0.110

- **Semi Auto Drive** (`semi_auto_drive`, page Car and the phone's menu, off by default): the stick (with Speed it up (Jason) a trigger too) gives you the car, and the drive waits; 1 s after you let go it drives on from where you are, to the waypoint, along the race's course or around. Our own driver keeps steering while only R2 (all the gas) or L2 (80 % brakes) is held. Your own driving helps count while you have the car. Reaching the waypoint, leaving the car or Stop end the drive. Not in the cinematic camera.
- The controller's hook tells the stick from the triggers (`asm/calls.s`, bit 1).

## v2.0.109

- **Catch slides** (`catch_slides`, page Car, Driving help, off by default): once the back wheels slide more than about 5 degrees, the back of the car is pushed against its slide (up to 5 or 9 m/s2, `hs_tail` in helps.h, APPLY_FORCE_TO_ENTITY 1.4 m behind the middle). Cars only, over 18 km/h, not with the handbrake, in the air or after a crash. The log says how many slides were caught, how long they took and how far they went.
- **Drive the race**: taken over in the middle of the course the car no longer counts as standing on the grid, so it gets loose when something is in its way (a log: 20 s behind a car).
- The log no longer gets a "race assist: a way of" line for every few metres of a way to a waypoint.

## v2.0.108

- **Faster reversing** (`fast_reverse`, page Car, Driving help, off by default): while you hold L2 and roll backwards the car is pushed backwards too, by 5 or 8 m/s2, fading out towards 60 or 90 km/h. Lets go with L2, the handbrake or gas. Cars only.
- The tests on GitHub run at the same time (`tests/all.sh`): a release is out sooner.

## v2.0.107

- **Drive the race: a proper start** (the user's log of v2.0.104, Beach Blast, four starts): the grid is 26 m beside the course and points 57 degrees off its way. Our driver took itself for lost there, crept for the line at 24 km/h, or backed up behind the car in front. Now a curve leads from the grid into the course, and it drives along that. In the simulator it is 79 m further 8 s after the start.
- **Race Assist** helps from such a grid too: it let go further than 18 m from the course.
- **Nitrous with Speed it up (Jason)** rests near the waypoint, where he slows down.

## v2.0.106

- **Race Assist** (page Race; `race_assist` and eleven more in config.txt, off by default): you steer, it does the gas and the brakes in a race with a course. The speeds come from the bends of the course (or of the practised racing line on the 18 courses that have one), the grip, the rain and what it has learned of the car. It tells the car only its throttle and brakes; there is no code in it that steers, pulls the handbrake or backs up. L2 is yours at once, R2 counts while pressed. It waits for the start, brakes for others only when there is no room to get past, and lets go when the race is over, off the course, in another car or when turned off. Brake for bends rests meanwhile. The page shows what it sees and does.
- **Race Advantage** (`race_advantage`, off by default): in a race engine x1.25, brakes x1.5, traction and stability control, unless yours are set higher. Your settings are never written over.
- **Brake strength**: our own limit of 40 m/s2 is gone, which made x2, x2.5 and x3 nearly the same at speed, and x1.25 and x1.5 are more than the hint they were. Now as Driving Overhaul does it where the car's own brake force cannot be set.
- **Speed it up (Jason) uses nitrous** (`partner_nitro`, on by default) in cars that have it: from 50 km/h, 2.5 s of straight road ahead, sooner to get past somebody; not while braking, sliding, or with somebody close in front. The rules are AutoDriveUnlocked 2.0's (MIT). How full the tank is cannot be read on the PS5: when it goes out it rests for 10 s.
- The release text only has what is new.

## v2.0.105

- **Races: no more waiting behind others** (the user's log of v2.0.104, Beach Blast: three stops of about 10 s behind cars that stood on the course, until "it got nowhere"): in a race AutoDrive 2.0 waits 0.8 s in place of up to 9. With room beside them it drives past at once. Without, it backs off, turns towards the way past them and goes. Before, to stand behind somebody cost it nearly nothing when it chose its way, and it backed towards the racing line, back behind the same car. In the simulator it gets past three and four cars that halt right in front of it; the old one stayed behind the four. Not confirmed on a console yet.
- **A page of its own for races** on the web page: Drive the race, Stop, Fair races, Launch control, Launch revs and Driving times, moved there from the page Car.

## v2.0.104

- **From Driving Overhaul (atef1995, GPL-3.0-or-later)**, page Car, Driving help, all off until turned on, for cars you drive yourself. The thresholds and curves are the mod's.
  - **Traction control** (`traction_control`): less engine power while the wheels spin, and from a standstill. Normal cuts to 25 %, Sport to 60 %. Wheelspin is seen as the engine speeding up more than the car.
  - **Stability control** (`stability_control`): less engine power while the car slides, up to 55 % less. Not while you pull the handbrake or are in the air.
  - **Brake strength** (`brake_strength`, up to x3): more braking while you brake. It is a push against the way you go, not the car's own brake setting as in the mod.
  - **Launch control** (`launch_control`, `launch_revs`): stand still, hold L2 and R2, the revs are held; let go of L2 to launch. The share is of the fastest the engine has turned in that car, or 6500 a minute until then.
  - **Driving times** (`driving_times`): 0-100 and 100-200 km/h of a launch, and the distance of each stop from over 95 km/h. In the log while one of these is on, also as a notification when turned on.
  - Not in it yet: the gearbox (Sport and Manual), the instruments on the screen, the hood camera, brake bias and launch grip.
- Host tested only. Not tried on a console.

## v2.0.103

- **Brake for bends** (asked for by the user; page Car, Driving help; on by default, light): you drive, and the car brakes by itself before a bend that you take too fast. It knows the bends of a race's course and of the way to your waypoint; without either it does nothing. It does not steer and never brakes below 25 km/h. The handbrake turns it off for as long as you pull it. Strong brakes earlier and goes slower. Not confirmed on a console yet.

## v2.0.102

- **AutoDrive 2.0 went wide in the bends of a race** (the user's log of v2.0.101, Beach Blast: twice 5 to 9 m outside the line after the same bend, behind the barrier, once until it stood still): on a course with a racing line it now takes bends with 70 % of the grip it thinks the car has (was 85 %) and brakes with 65 % (was 80 %). In the simulator no wall is touched with a good, a middling and a poor car. Not confirmed on a console yet.
- **Drive the Race pressed again on the grid** no longer starts the driver over: it says that it waits for the start.

## v2.0.101

- **Racing lines** (asked for by the user): Drive the Race with AutoDrive 2.0 knows 18 courses (Beach Blast, Airport Run, Freeway Run, Little Cuba Run, Mural Tour, Port Cruise, Rialto Run, Shoreline, The Tunnel, Street race, and the loops in Gellhorn) and drives their practised racing line, with how fast each place can be taken. Lines from [Formula GTA](https://github.com/pancakeofwallst/formulagta) by pancakeofwallst (GPL-3.0-or-later). The course is known by its shape; on any other one it drives as before. On a known course it no longer slows down for road that it has not looked at yet, and uses more of the car's grip and brakes. In our simulator a lap of Beach Blast takes about 80 s in place of 91 s. Not confirmed on a console yet.

## v2.0.100

- **Drive the Race lost the course at the start line** (the user's log of v2.0.99: "at 472 of 510 on the grid, on to 509", then "440 m beside the course, at 509 of 510"): a course that ends where it begins was read as one with an end. The grid stands before the line, so with Speed it up (Jason) the car went wrong seconds after every start. It is driven round now, lap after lap. One that goes from one place to another still ends at its finish. Not confirmed on a console yet.
- **The driving help and our own driver stop when the game is closed** (the same log: "DMAP write failed" 20 times a second until the next game was attached).

## v2.0.99

- **The screen stayed black after the trip to the gym** (reported by the user, The Y Hotel, D-pad Up): D-pad Up also opens the phone, so the phone opened on the same press as the trip began. The trip went well, the screen never came back. As in Derksniff's mod the buttons of the choice are now kept from the game while it is shown, and until the button is let go. No trip starts while the phone is up. After every trip the ELF looks whether the screen is light again, and takes the fade back once more if not; the log says it. Not confirmed on a console.

## v2.0.98

- **VIREE VI's icon in the phone beside FruitBasket** (reported by the user: the menu in the place of News did not work): FruitBasket adds parts of its own to the home screen (a card, a name, a second page), and our icon was only found by counting the game's own 23 parts. With FruitBasket in the game it is now found by the shape of the icons. Menu in the phone no longer needs to be off. The log says what the home screen looks like then ("phone: another home screen"). Not confirmed on a console.

## v2.0.97

- **Flee the Cops** (asked for by the user): the button Get away from the police on the page Car is replaced by it, and the phone's menu has it too, as a row of its own after Drive the Race. It is the flight of v2.0.96: the game's own while they see you, our roads when they have lost you. The setting that does it by itself with stars is called Flee the Cops automatically. Not confirmed on a console.

## v2.0.96

- **Only two driving types** (asked for by the user: "jag vill bara ha autodrive 2.0 och speed it up jason"): AutoDrive 2.0 (key `racing`, the one that is chosen from the start) and Speed it up (Jason) (key `partner`), in the phone, on the page Car and in config.txt. RydeMe's becomes Jason's, every other one AutoDrive 2.0. Learn from the game's driver is gone too (asked for by the user).
- **Read the police writes its own log**, `/data/viree_vi/police.log` (asked for by the user): every reading is added with its date, and no restart of the console, the game or the ELF takes it away. The page Log has a button for it, and Copy all logs has it at the end.
- **Away from the police, combined** (asked for by the user): while the police see you (evasion state 1) the game's own TASK_VEHICLE_MISSION_PED_TARGET, mission 8 (flee), from the driver of the nearest police car: ability and aggressiveness 1, reckless style 0x18033c, 162 km/h, no end before 100 km, all as LPDFR's `driveFlee` (lpdfrmod/lpdfr). When they have lost you, for about four seconds, our own roads away from the police cars and the search area take over; seen again, the game's flight again. Three stops in one flight, or no police car with a driver that scripts know: our own roads. Not confirmed on a console.

## v2.0.95

- **Traffic makes way rests during missions** (asked for by the user): while the game's own mission flag is set no car is asked, those already asked are sent back, and it goes on after the mission. Drive the Race keeps it. The flag is what the game's SET_MISSION_FLAG writes, read out of the user's eboot. Newer game update only. Not confirmed on a console.

## v2.0.94

- **All menus in English**: the menu in the phone and the web page (asked for by the user). The names of the settings in config.txt are the same.

## v2.0.93

- **The menu in the phone looks like the one of gta6-phone-menu** (gabeparra, MIT; asked for by the user): five large rows at a time with a bar beside them, a count at the top, the values in boxes (green when on), a line for what goes on and one for the buttons. Our icon is green while Auto Drive drives. The rows are ours, the cheats and vehicles of that menu are not in. Not tried on a console.

## v2.0.92

- **VIREE VI in the game's phone, in the place of News** (`phone_menu`, on; page Bil turns it off), asked for by the user. Drive to the waypoint, the type, drive around, the race, armour, traffic makes way, fair races, stop. After gta6-phone-menu (gabeparra, MIT), which is made for the older game update; the addresses of the newer one are from OpenLeonidaMenu (jamesst20, MIT). Ours has another list of rows and another icon, and its drawing is a list of calls made by the ELF, because there is next to no room for code in the game. While the menu is open the D-pad, Cross, Circle and Square do not reach the game; when the phone is put away they all do. Not tried on a console.

## v2.0.91

- **Auto drive in the cinematic camera, done as AutoDriveUnlocked 2.0 does it** (EraSoftware, MIT). The user: it does not work (v2.0.90). Found by reading, no log yet: ours was given to the car while the game's own auto drive stayed on, and when the game then said that its own was off, ours took that for the player's stop. Now the game's own is switched off first (SET_PLAYER_AUTOPILOT_DISABLED), holding Circle for half a second stops ours, and the game has its own back when Circle is up. The start is also seen by the driving task in the car, should the game's function say no. L2 gives the game's Speed 3 again. More lines in the log ("cinematic:").

## v2.0.90

- **Hotel fast travel: no longer in the ceiling.** The game puts a person 1.03 m above the height it is given, and ours was the middle of the body: 1 m too high on every trip on foot. In The Y Hotel's corridor (2.70 m high) the head went into the ceiling, and twice the player hung there (the console's logs, v2.0.88). Now the feet are put on the floor. It was not the door, as v2.0.89 took it to be: the place outside the room is the old one again. If the game should take a height as it is, it is put right before the player is let go. The check after each trip stays.

## v2.0.89

- **Auto drive in the cinematic camera** (`cinematic_drive`, page Bil), asked for by the user. 1 (the default): R2 once more at the game's Speed 3 gives "Speed it up (Jason)", L2 goes back to the game's own, as Speed 4 of AutoDriveUnlocked 2.0 (EraSoftware, MIT) is added there. 2: it takes over as soon as the game's own starts. 0: off. A waypoint is needed. Holding the button stops it as in the game; when the camera is left Auto Drive drives on. Differs from AutoDriveUnlocked: the game's list on the screen still ends at 3, and its driver is the game's own hurried one.
- **Hotel fast travel, The Y Hotel**: with the room's door shut the player could be put into the door itself and not move any more (the console's log, v2.0.88). The place is now 1 m from the door. After every hotel trip, still in the dark, it is checked that the player does not stand inside something; if so the next place is tried, and at last the door the trip began at.

## v2.0.88

- **Skip Trip**: D-pad Left and R3 no longer have to be seen at the same moment, within 0.7 s of each other is enough. It also works while Auto Drive flees from the police; there the buttons did nothing, without a word (the console's log, v2.0.86). The log says so when only one of them was pressed.
- The search for the game's functions by their ids can no longer give the function before the right one. All 50 in use were checked in the game's file and were right.

## v2.0.87

- **Racing** no longer steers or brakes for people on foot, on the way to a waypoint and in races, as the user asked. AutoDriveUnlocked's own driver goes round them; its Speed 4 with the game's driver ignores them, as here. Until the steering test is done the game's driver is told the same. The other driving types are unchanged.

## v2.0.86

- **Quiet siren** uses the game's own function for it now, SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON (name and use as in LPDFR and ViceHook): no sound to turn off, no lights. Still off by default.
- **Traffic makes way**: cars about to cross your way brake and wait until you are through, 8 s at most, as in Make Way (nilszh, MIT).

## v2.0.85

- **Quiet siren** (page Bil, off by default, an experiment): while the traffic is to make way your car gets the game's own siren state, without the sound, so that the game's traffic reacts as to a police car. It comes on top of the order each car ahead gets. If a car does not take it, it is left as it was; the log says so.

## v2.0.84

- **Skip Trip** left the game loading the world around the place you were put down at: further away there were no cars, nothing to hit on the road, and the graphics memory stayed full (the console's log, v2.0.81). Now the car goes there first, held still in the dark, and the game loads around you as it always does. This differs from AutoDriveUnlocked, which has the game load the far place.
- **Traffic makes way** never asked anybody: every other driver was taken for you, because only half of the 16-byte id was compared. The same in **Fair races**: every opponent was left out. Both compare the whole id now.

## v2.0.83

- **Skip Trip** is on D-pad Left + R3 instead of D-pad Down twice, while Auto Drive drives to the waypoint. The button on the page Bil is still there.

## v2.0.82

- **Run indoors**: the console's log says that the game's flags hold, so that part does what the original does; it was still a walk. Now also what VISE's menu does (letilav0, MIT): indoors the player's highest pace is set to a sprint, outside it is let go.
- **Hotel fast travel**: it works on a console (v2.0.80), but at The Y Hotel the player got stuck: the original puts you 2 m inside the room, behind its shut door. Now outside the door, facing it. A button on the page Bil takes you back to the door the trip began at, and the log says where the player stands afterwards.

## v2.0.81

- **Driving helps** (page Bil, Körhjälp), after better-driving (mirrox1337, sephirods; MIT), with its numbers and defaults: steady launches, steady cornering, motorcycles too, more help in the rain, engine power x1.25 / x1.5 / x2, sturdy vehicle, tyres that never burst, seat belt. The switches go through the game's own script functions every 3 s. Steadying and power need every frame and use the own driver's way into the game; the push is worked out from the frame before. Left out: the speed limit hold, the sport gearbox and its own autodrive.
- **Our own driver uses the indicators** before a street corner and when it changes lanes, not in races.

## v2.0.80

- **Hotel fast travel** (`hotel_travel`, on by default), the other half of Derksniff's Sprint Indoors & Hotel Fast Travel, left out in v2.0.58: into and out of Bayside Apartments, The Y Hotel and Pegassi Residences, with its places. Differs from the original: the choices are a notification, not drawn on the screen; the floors are offered at once, without a press before; the game sees the D-pad too; it does not know whether you are in a mission.
- **Skip Trip**, as in AutoDriveUnlocked 2.0: dark, the far place is loaded, the car is put on the road by the waypoint, the clock moves on. A button, or D-pad Down twice while Auto Drive drives there (2.0 has triangle, but the game would let you out of the car). It takes the road nearest to the waypoint, not open ground beside it, and no boats or aircraft.
- **Flashes at the car ahead** (`auto_flash`): headlights and indicators, by itself, when the traffic is to make way.
- **The traffic makes way**: a car whose direction could not be read was passed over without a word in the log. The game is asked for it now, and the log counts every reason.
- **Run indoors**: looked at four times a second instead of twice, and the log says every other minute whether it holds and how often the game has set it back.

## v2.0.79

- **Racing, own driver, overtakes instead of standing behind cars** (console log of v2.0.78: up to 2 s for one look around while it stood, 52 frames of waiting). Behind a car it looked where else the road goes, step by step, and waited for each answer. That goes on in the background now. Whether the cars in front of it are parked is one question, not one each, and the room around the car is asked for once. What it counts in looks around (how long it has been held up, before it takes more risk) goes by the clock. In the test drive behind a queue, with the other lane creeping on: before 5 km/h and stuck, now 124 to 137 km/h on average.
- The log page has a button that copies all of the logs to the clipboard: 120 KB of this run and the end of the one before.
- The test drive's brakes work backwards too, as in the source's own.

## v2.0.78

- **Racing, own driver, thinks faster**: the console's log said 120 to 1000 ms for each look around, up to 4.7 s, so it steered by an old picture. (1) At less than 18 km/h its questions changed with each metre the car moved, so it began anew up to 14 times and then went without an answer; that also kept it standing behind things. (2) Reading the game's 700 vehicle places took some 50 ms each time; where they are is remembered now. (3) The ground ahead is asked for in one go. In the test drive: 883 to 300 ms at a crawl, 233 to 86 ms at speed. The log now says how long it waits for the game and how long it reads the others.

## v2.0.77

- **Auto Drive, aggressive**: Kerosene's own again (v0.14.0), to the bit: aggression 1.0, the oncoming lane and dirt tracks at all times, at most 200 km/h, 40 for the last 80 m. What we had put on top is gone: the racing setup, the speed that climbs from 130, slowing for bends, squeezing past queues. It has no "brake for people" bit.
- **Racing**: until the steering test is done the game's driver drives as in "Speed it up (Jason)", not the aggressive way. "Egen förare" was the same then and is gone from the list; who had it chosen has Racing now.

## v2.0.76

- **Racing, own driver**: the 60 km/h until the steering test is done now hold in races too, as in AutoDriveUnlocked. Leaving races out was our own idea, and the test never got its chance there: three starts on a console, 75 s, always too fast or in a bend. It is needed once; after it there is no limit.

## v2.0.75

- **Fair races**: the first race on a console turned the game's rubber banding off (three times), but none of the others was found, so their power and top speed were left as they were. They were looked for among the cars that have a driver's block; now in the game's list of all vehicles. The log says how many are near and how many belong to the race.

## v2.0.74

- **Fair races** (`fair_races`, page Bil: Rättvisa lopp, on by default): in a race the game no longer helps the others. Its rubber banding is turned off, their extra power and top speed are taken away, they do not go faster than their cars can, and the check that puts a stuck one back is off. Also when you drive yourself. The idea is No Rubberbanding's; the code is our own. Unlike that mod it does not move a car back that the game has put near you.
- Not confirmed on a console yet.

## v2.0.73

- **Own driver and Racing, the steering**: two console logs showed that the car never did what our driver told it, so the game's driver drove, and slowly. The names of the wheel, gas and brakes were given to the game the wrong way round; it is corrected after the game's own code. The nitrous had the same fault.
- **Racing**: "Kör till markören" in a race without a mark on the map drives along the race's course, instead of asking for a waypoint.
- Not confirmed on a console yet.

## v2.0.72

- **Auto Drive, new type Racing** (`racing`): Speed 4 of AutoDriveUnlocked 2.0: our own driver without a speed limit, to the waypoint and in races. Until its steering test is done the game's driver drives the aggressive way, with the game's racing setup.
- Not confirmed on a console yet.

## v2.0.71

- **Own driver**: until the steering test is done the car does 60 km/h at most, as in AutoDriveUnlocked. Without that it was too fast for the test all the time, and the game's driver drove, in races too. It is needed once; after it there is no limit. Races are not slowed down for it.
- Not confirmed on a console yet.

## v2.0.70

- **The traffic makes way**: the v2.0.69 log still showed none asked, now with the ids at hand. Which cars are asked was narrower than in Make Way (nilszh), which this is built on; the limits are Make Way's now: 9 m to each side, from 6 m behind, all that go roughly your way or towards you, faster ones too. Which way a car points is read from the car itself. The log counts every reason why one is not asked, all the time.
- Not confirmed on a console yet.

## v2.0.69

- **The car's speed on the TV** (the subtitle line) is gone. The page Bil still shows the speed.
- **Auto Drive, no speed limit**: every type but Lugn asks the game for 432 km/h, more than the cars do (it was 90 to 288 depending on the type). It still slows down for bends and before the goal. Aggressive starts at 130 and goes up as the road lets it.
- **Own driver**: nothing holds the car back while the steering test is waited for. The test itself is as in AutoDriveUnlocked: on a straight, below 94 km/h.
- Not confirmed on a console yet.

## v2.0.68

- **The traffic makes way**: a log from the console showed up to 72 cars around, some of them ahead, and none asked. The ids of the cars were looked for in the wrong place; they are in the list that the game makes when asked for the cars around (layout after VISE by letilav0, MIT). The log now says how many had no id or no driver.
- **Own driver**: each test of the steering was cut short because a frame took 136 to 200 ms. The game's memory is read in a quicker way, and the other cars are not looked up during the test. While it waits for the test the car may do 80 km/h instead of 60, and after 40 s its full speed.
- **Own driver**: a car that stood still while the test was waited for is noticed and got going again.
- Not confirmed on a console yet.

## v2.0.67

- **The car's speed on the TV**: a line at the bottom of the screen, where the subtitles are. Page Bil, **Fart på tv:n**: off, while Auto Drive drives (as it comes), or in every car. The way in is after VISE by letilav0 (MIT). Not confirmed on a console yet.

## v2.0.66

- **Own driver**: Auto Drive could die right after its start. The own driver has a thread of its own, and the console's memory can only be reached by one at a time: the two mixed up each other's reads and writes. They wait for each other now. Do not use the type "Egen förare" in v2.0.65.

## v2.0.65

- **Own driver**: it could not start beside FGNG, which uses the place in the game that it was put in. Its code is a third of the size now and sits in two gaps nobody uses.
- **The car's speed** is shown on the page Bil, once Auto Drive has been started or the traffic makes way for you too.

## v2.0.64

**Auto Drive: our own driver (test)**
- New type **Egen förare** (`own`): the driver of EraSoftware's AutoDriveUnlocked 2.0 (MIT) instead of the game's. It sees the road, walls and cars, plans, steers, brakes and gets out of trouble itself, to the waypoint and in races. The first time it tests the steering on a straight at 60 km/h. If it cannot drive, the game's driver goes on.
- The police, the traffic that makes way and taking over with the stick work as before.
- The speed slider is gone from the web page.
- Tested in a made-up game only, not on a console.

## v2.0.63

**Auto Drive: faster in races**
- It was slow: the game's driver got a point only 200 to 600 m ahead and slows down for the end of its way. The point is now 500 to 1200 m ahead, the next one comes long before it, and never one that a shorter way than the course leads to.
- The log says the speed and the point each time.

## v2.0.62

**Auto Drive: races**
- **Kör tävlingen** on the web page: drives along the race's own course instead of to the waypoint, up to 288 km/h (432 with that type). On the grid it waits for the start; when the course is gone it stops. That a race's course is a route of kind 3 in the mission's slot is known from sephirods' Coil FSD (MIT).

## v2.0.61

**Auto Drive: away from the police**
- With stars, Auto Drive first drives away from the patrol cars and from where they look for you, from road to road, until the stars are gone. Then it goes on to the waypoint, or as before. On by default (`police_evasion`); also as a button on the web page.
- The car's direction (to look behind) is no longer searched for in the game: its place is known.

## v2.0.60

**Auto Drive**, types Speed it up, 432 and Police
- Stands still behind something without a crash: goes round it after about a second instead of waiting (the game's own wait is about 9 s; which driving bits do that is from ViceHook's notes). Backing up comes next, if that did not help.
- Does not back up when a car stands close behind.
- Every car with a driver makes way: the police, deliveries and cars that stand still too. Only the story's own cars are left alone.

## v2.0.59

**Auto Drive, type Police**: works without reading the police first: 250 km/h, their style and the racing bit, as read in a chase on the console. "Read the police" also finds them when their task does not hold the player.

## v2.0.58

**Run indoors** (`sprint_indoors`, on; after Sprint Indoors & Hotel Fast Travel by Derksniff, MIT): run in hotels, safe houses and shops. Can be turned off on the web page while playing.

## v2.0.57

**Auto Drive**
- The traffic makes way: the places of the other cars were read without their map square, so none was ever found ahead (seen in a log from the console).
- Braked hard and stands still, without a crash: backs up and drives on after 2.5 seconds (was 8, and the first time without backing). Other stops of the hurried types: 4 seconds.

## v2.0.56

**Auto update works within minutes**: looks at start, when the game is closed and every 10 minutes (was every 6 hours), with a fresh list (Payload Manager's own could be 3 hours old), and starts the new version by itself. Never while the game runs.

## v2.0.55

**Auto Drive after a crash**: backs up and drives on after about a second instead of eight, further back each time, and starts the engine again when the crash stopped it. Every type but calm.

## v2.0.54

**The traffic makes way**: ordinary cars ahead move aside while Auto Drive drives (every type but calm), or also when you drive yourself; they go back into the traffic when you have passed. Page Bil, **Trafiken väjer**. After Make Way (nilszh) and SirenMod (Doffo-1), both MIT, and PartnerDrive (kazby).

## v2.0.53

**Auto Drive: new type Speed it up (Jason) 432 km/h**: the same driving as Speed it up (Jason), asked for 432 instead of 288 km/h, to compare the two.

## v2.0.52

**Auto Drive: new type Speed it up (Jason)**: the game's own driving with the values Jason and Lucia have when they drive you and you ask for more speed, up to 288 km/h (read from the game by kazby, PartnerDrive). Both Speed it up types now brake for the waypoint earlier the faster they go, and keep the game's own way in to it.

## v2.0.51

**Auto Drive: new type Police, 6 stars**: drives with the style, speed and racing mode read from the police themselves. Press **Läs polisen**, get six stars, be chased for two minutes, press again; once is enough, it is kept.

## v2.0.50

**Läs polisen**, a button on the page Bil: writes to the log how the cars around you drive and which of them are after you, for a police driving type later on. It only reads.

## v2.0.49

**Auto Drive: new type Follow**: the driving flags and the racing mode Jason and Lucia have when they follow in a car of their own (found by distrlct1, kerosene-convoy). It drives your car to the waypoint or around; nobody is followed.

## v2.0.48

**Auto Drive, aggressive**: the car and its driver are set to racing, with two of the game's own functions, as the game does with a companion who follows in a car of their own (found by distrlct1, kerosene-convoy). Off at a crawl, and as before when Auto Drive ends.

## v2.0.47

**Nothing turns itself off any more** after a game that ended early: the guards of snow, Water Sun Fix, Coke Baggie, Manifesticks and the radio station's note are removed. **Our own 120 Hz output is removed** (`refresh_hz`, old lines are taken out of config.txt).

## v2.0.46

**Remove Regional Censorship** no longer turns itself off. Its guard took a game closed within 40 seconds, or a newer copy of this ELF, for a crash; it is gone.

## v2.0.45

**Auto Drive**: hard braking no longer counts as a crash, which made aggressive slow down for nothing. The console's log shows RydeMe's own driving in the player's car, with the hurried pace.

## v2.0.44

**Auto Drive, "Speed it up (RydeMe)"** now asks the game for RydeMe's own driving, in a hurry, instead of only borrowing its style. When the game does not take it for the player's car, it drives the old way and the log says so. The learning button logs the pace of the driver's task. Not confirmed on a console yet.

## v2.0.43

**Auto Drive, "Speed it up (RydeMe)"**: the driving style RydeMe gets after "hurry up", as traced by distrlct1 (kerosene-convoy): no red lights and not held to the speed of the road, but still braking for cars and people. Not confirmed on a console yet.

## v2.0.42

**Auto Drive, like the game's own driver** (was "Speed it up"): works without learning first, with what was read on the console; the game fits the speed to the road. Fast, aggressive and off-road got the two bits every driver of the game has. The learning button now also looks for what "speed it up" changes in the driver's task. Not confirmed on a console yet.

## v2.0.41

**Auto Drive, "Speed it up"**: a new type that drives like the game's own driver. Press *Lär av spelets förare* on the page **Bil**, ride along (the other of the two, or a taxi) and ask for more speed: the ELF reads the driving style, speed and aggressiveness from the driver's task and keeps the fastest. **Aggressive** goes round a queue at once, and backs up for room when it stands too close; it starts at 130 km/h instead of 90 and reaches the speed you picked much sooner. Every type but calm **slows down in bends** and speeds up again when the road is straight. Not confirmed on a console yet.

## v2.0.40

**Auto Drive, aggressive**: stays on its own side of the road unless it passes a queue, starts at 90 km/h and speeds up to the speed you picked only while the road is open; after a crash it slows down for a while. The log has a line for every crash. Not confirmed on a console yet.

## v2.0.39

**Auto Drive brakes for cars and people** in every type. In v2.0.38 aggressive only swerved and hit what was in its way; fast and off-road never braked either. Only calm waits at red lights; aggressive squeezes past a queue at 30 km/h and then goes on at its own speed. Not confirmed on a console yet.

## v2.0.38

**Auto Drive, aggressive**: no longer waits behind the cars at a red light. The type taken from Kerosene told the driver to stop for cars ahead; it now goes round them, uses the oncoming lane and runs red lights. Not confirmed on a console yet.

## v2.0.37

The web UI is on port **4206** now (was 42069). The tile on the PS5 follows by itself.

Auto Drive and vehicle armour, from a review:
- The left stick, L2, R2 and the stop button work while the car brakes at the waypoint too, and the braking ends after 4 seconds even when the game does not answer.
- Stopped while the game is paused: the car is let go as soon as the game answers again. It drove on before.
- Vehicle armour says when the game did not answer every call, instead of "off" or "on".

## v2.0.36

The **VIREE VI app in the PS5's Media tab** is installed again when an earlier install failed: the ELF only looked whether its files were there and never tried again. The Log page has a button that installs it again.

## v2.0.35

The web UI is on port **42069** now (was 8095, which Dump Forge uses too). The VIREE VI tile on the PS5 follows by itself; bookmarks and home screen icons on a phone must be made again.

## v2.0.34

**Vehicle armour and Auto Drive**, new page **Bil** in the web UI (newer game update; after [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit, MIT).
- **Vehicle armour**: bulletproof glass, tyre armour, the strongest body armour and a protected fuel tank on the vehicle you sit in. It is a button on the web page, not an item in the game's own mod shops.
- **Auto Drive**: to the waypoint along the GPS route, or around the city. Type: calm, fast, aggressive or off-road; 30 to 200 km/h; both can be changed while driving. The left stick, L2 or R2 takes over. Cars only.
- Nothing of it goes into the game before you press a button. Not confirmed on a console yet.

## v2.0.33

**Heavier thunder rain has no crash guard any more** (the maintainer's request): the rain and the closed sky go in as soon as `heavy_thunder` is on and never rest after a crash. If the game keeps closing in a thunderstorm, turn it off yourself. The Coke Baggie and the Manifesticks keep their guard.

## v2.0.32

Max Focus stays enabled across quick game exits, including crashes. The web UI shows a pending search while character data is missing. Save backup and validation checks remain in place.

## v2.0.31

Nearby NPCs on 003 uses seven smaller blocks with FGNG, accepts compatible NPC types and logs the number of stored handles. The test build worked on 01.003.002 with FGNG.

## v2.0.30

The 003 Nearby NPCs toggle now installs during the delayed patch pass. With FGNG it uses two smaller code regions and skips installation if either is occupied. The player clothing patch is unchanged. Console testing is pending.

**New in v2.0.29:** after a kernel panic on the maintainer's console (cause not known yet; Water Sun Fix may have been on). **Writes through the kernel's direct map are cut to 4 KB** (Leonida Enhanced Edition 3.2.0 found it: one `kernel_copyin` of 8 KB or more can wait for ever, and one far over 64 KB is a panic). Ours only takes that way when the normal one is refused; the Manifesticks' price list went in pieces of 64 KB. **Water Sun Fix**'s guard is on the disk before its search starts, not only once it writes, and tells a console that went down from a game that closed. New test: `tests/ptwalk_host.c`.

## v2.0.28

Restored the optional Nearby NPCs clothing toggle for 01.002 and added experimental 01.003 support in the ELF. Enable `no_clothing_nearby_npcs=1`, then hold D-pad Left and press R3. On 003 the patch checks for memory conflicts before installation. Both versions passed emulator tests. Console verification is pending.

**New in v2.0.27:** a second console log of v2.0.25, with No Yellow Tint off, ended the same way: the game was gone 1.3 s after the **Manifesticks** had put their one call of the game's malloc into the game's frame. That call is out. The radio station's code, which gets its own memory from the game, asks for theirs too, so the sticks need the radio station (`radio_station=1`, songs in the folder). Not confirmed on a console yet.

**New in v2.0.26:** **No Yellow Tint is removed.** It took the game down in v2.0.25: it kept its numbers behind its code, and the game's code memory can be executed but not read. The other new parts go in one at a time, 15 s apart, and one that takes the game down rests at the next start until it is switched off and on. The same guard for Remove Regional Censorship covers 40 s of the start instead of 60, so it is not blamed for another part. Not confirmed on a console yet.

**New in v2.0.25:** fixes v2.0.24 beside FGNG, seen in a console log: the game closed 4 s after the closed storm sky was written, because its place was FGNG's shared block. No Yellow Tint, Coke Baggie and the Manifesticks saw that their places were taken there and stayed out. All of it moved to memory FGNG does not use, and the storm sky looks first too. Mandy replaces Lucia kept 24 bytes in the same block on the newer game update: moved. Not confirmed on a console yet.

**New in v2.0.24:** from Leonida Enhanced Edition 3.1.0 (lowbit), newer game update only: **heavier thunder rain**, **No Yellow Tint**, **Coke Baggie** and the **Manifesticks** in the shops. **Remove Regional Censorship** went in 45 s after the start there, after the game had made up its mind; now it goes in at the start, and rests by itself if the game closes within a minute of a start with it. The items have no picture. Not confirmed on a console with this ELF yet.

**New in v2.0.23:** **Rain fix** gives every kind of rain the dark clouds of the game's own rain, as Leonida Enhanced Edition 3.1.0 does. Before, light rain got the overcast sky, where the sun still came through. Not confirmed on a console with this ELF yet.

**New in v2.0.22:** shorter release text; the full history is in this file. Nothing changed in the patches.

**New in v2.0.21:** **Max Focus** looked for the maximum one place too early in the game's list: the console log said that place is number 32 (melee stamina), not 33 (Focus). Fixed. HEN Cheats' and Pouya's Max Focus (75), which this pack had before, use that same place. Not unlimited. Confirmed working on a console.

**New in v2.0.20:** **Max Focus** did nothing in v2.0.19: its check of the game's code looked one byte off and stopped (seen in a console log). Fixed. Still not unlimited; the effect in play is not confirmed on a console yet.

**New in v2.0.19:** **Max Focus** rebuilt (newer game update). Writing level 4/4 skips the step where the game raises the character's own maximum, so the menu said 4/4 and the meter stayed the same. Now that maximum (`PA_SpecialAbilityMax`) is raised with the game's own function, up to the limit the game itself has. **Not unlimited:** Focus runs out and comes back as usual. The made-up meter size of 26 is gone. Works again after a load, a death or a switch; your own values come back when you turn it off. Jason and Lucia were mixed up in the log; fixed. Checked with the game's own function in an emulator; the effect in play is not confirmed on a console yet.

**New in v2.0.18:** the **Focus meter** is back to exactly the code of v2.0.14: raised to **26**. The 50 of v2.0.15 and the filling of v2.0.16 did not work on a console and are gone.

**New in v2.0.17:** the **radio station in the car** is always on by default. Before, the ELF turned it off by itself when the game closed within 60 s of the station starting. If it is off now, it is turned on once at the first start; turn it off in the web UI after that and it stays off.

**New in v2.0.16:** the raised **Focus meter** is now also **filled** when it is raised, and raised at once when you use Focus. In v2.0.15 it held 50 but had only about 8 in it, so Focus lasted no longer than before. After that it runs out and refills as usual. Not confirmed on a console yet.

**New in v2.0.15:** the **Focus meter** is raised to **50** (v2.0.14: 26; the game's own was 15 in the log). 50 is our own number, not the game's 4/4. It still runs out and refills as usual. v2.0.14 raising the meter and Max Relationship are confirmed on a console; 50 is not yet.

**New in v2.0.14:** **Max Relationship** now raises the relationship as soon as it falls, at any level. Before, it only did so at 3/4, so 4/4 first had to fall to 3/4 (Crazy in Love). It still stays within what the story allows. **Max Focus in play** did nothing in v2.0.13: one of its two places in the game was wrong, and the ELF's check stopped it; fixed. Not confirmed on a console yet.

**New in v2.0.13:** **Max Focus in play** (`max_focus_save=1`, newer game update): until now only the level in the stats menu was raised, and the game kept the old size of the Focus meter. The ELF now also tells the game itself about level 4/4, through the game's own functions. If the game still gives the meter less than twice its level 1 size, the meter is raised to that. It starts a minute or two after the save has loaded, and switching it off puts the meter back. The log shows the meter's size (`max_focus:` lines). Also new in the log: `relationship:` lines that tell why Jason and Lucia's relationship falls (story ceiling, locked or broken). Not confirmed on a console yet.

**New in v2.0.12:** on the newer game update, Autosave, First person, Remove Regional Censorship and Max criminal profile go in 45 seconds after the game's start instead of at it: some starts closed about 5 seconds in, with FGNG and 120 Hz off too, and only since those four were in from the start. Which one it is, or whether this cures it, is not confirmed on a console yet.

**New in v2.0.11:** shown as `vireevi.elf` under active processes in PS5 Payload Manager. `max_focus_save` could not write in v2.0.10 ("failed for Lucia" in the log): fixed. **120 Hz beside FGNG comes from our own patch** (`refresh_hz`, newer game update): it goes in right after FGNG's part of the game's launch, and FGNG stays at 30 to 60. v2.0.9 and v2.0.10 set FGNG to 40 to 120 instead, and the game closed at the start with it; that setting is put back once. If the game closes within a minute, 120 Hz rests until `refresh_hz` is switched to 60 and back. Not confirmed on a console yet.

**New in v2.0.10:** the old patch **Max Focus (75) is removed** (XML and ELF): it did not work. **`max_focus_save`** (Focus 4/4 in the stats menu, off by default) now waits until the save is loaded and has not changed for 30 s before it writes, checks again right before the write, and rests if the game closes within a minute of it. Not confirmed on a console yet.

**New in v2.0.9:** on the newer game update, First person, Remove Regional Censorship, Autosave Every 5 Minutes and Max Criminal Profile were skipped when FGNG ran beside this ELF: both used the same free places in the game. Ours have moved. **120 Hz beside FGNG:** `refresh_hz=auto` (the default) now sets FGNG from 30 to 60 to **40 to 120** on a PS5 Pro (`120`: on any console, `60`: leaves FGNG alone); before, 120 Hz stayed off when FGNG was set to 30 to 60. Without FGNG our own 120 Hz works as before. **New, off by default: `max_focus_save=1`** sets Focus to 4/4 in the stats menu for Jason and Lucia, which the game saves; `max_focus_save=0` puts your own levels back (keep a copy of your save the first time). Not confirmed on a console yet.

**New in v2.0.8:** the weather comes from **Leonida Enhanced Edition** (by lowbit) by default: its **Weather fix** (`leonida_weather_fix=1`, new: weather a mission left stuck is let go, the season follows the story) together with its **Rain fix**. **Markov weather is now off by default**; a config from an older version is switched over once, set `weather_markov=1` again if you want it (Weather fix then rests, also while `weather_lock` is used). VI-Patch's **Weather fix** and **Weather fix Classic are removed** (XML and ELF). Pouya's **Full weather fix (181 days)** is still there, off by default. The XML has no Leonida fixes: they need the ELF. Not confirmed on a console with this ELF yet.

**New in v2.0.7:** works with **FGNG Community** (by johnnybarroso, the FGNG build that also knows the newer game update). FGNG builds that know more than one game version only read patch files that name the game; the file we hand over now does, so our patches can go in at the game's launch there too, instead of 45 s later. Start FGNG first, then VIREE VI, then the game. Not confirmed on a console yet.

**New in v2.0.6:** the **radio station in the car** can come on: the ELF did not accept the addresses of the game's own station settings, so the hidden station was never found ("hidden station not found in 141 stations" in the log). It also waits up to 5 minutes for the game's station list (was 50 seconds). Not confirmed on a console yet.

**New in v2.0.5:** **Close game fix and 120 Hz work beside FGNG when its Auto-Launch is Off:** the ELF waited 45 s for FGNG although FGNG left that start alone, too late for Close game fix (it must be in within about 6 s). It now goes in at once, and says so when Close game fix came too late. **When FGNG does run, our patches now go in first:** they are handed to FGNG, which puts them in at the game's launch before the game runs (`xml_patches=1` is set in its settings, unless you have XML files of your own in its folder). Also: the **radio station in the car** (`radio_station`) is now on by default when there are songs in the radio folder. A `radio_station=0` already in your config.txt is kept: switch it on in the web UI. Not confirmed on a console yet.

**New in v2.0.4:** **Remote Play vibration fix** by brianbri6 and VibePorter (from Leonida Enhanced Edition): controller vibration over Remote Play. On by default in the ELF (`remote_play_vibration_fix=0` turns it off). Not confirmed on a console yet.

**New in v2.0.3:** Autosave moved to a spot fewer other packs use (it could be skipped with "used by another mod"). **Max Strength and Max Cardio are removed.** New test, off by default: **`radio_station=1`** makes your music a station on the car radio's wheel (VIREE VI, last on the wheel), from Leonida Enhanced Edition by lowbit, built on VI-Patch by ZiZc3. Not confirmed on a console yet.

**New in v2.0.2: new name, VIREE VI** (was GTAVI XML Patch). The ELF is now `VIREE_VI.elf` and has a new id in PS5 Payload Manager, so an older copy does **not** update to it by itself: install VIREE VI once and remove the old entry. Your settings move from `/data/gtavi_xml/` to `/data/viree_vi/` at the first start. `PPSA38500.xml` keeps its file name (PS Patch System needs it).

**Also new in v2.0.2:** the FPS cap and internal resolution (`fps`, `res_pct`) are **removed** from the ELF: the game keeps its own values, 120 Hz output stays. Also new: on the newer game update: the **story-aware Weather fix** (3.3) instead of the month-based one, No clothing 2.2, Mandy replaces Lucia 1.1 (also on loaded saves), Max Criminal Profile (there it is VI-Patch's *No criminal profile*: always Professional) and the confirmed place for Remove Regional Censorship, all from VI-Patch's port to that update. New there: **Autosave Every 5 Minutes**, **Max Strength / Cardio / Focus** and **Real Snow**, with addresses found by comparing the game code of both builds, so every patch in the ELF now has an entry for the newer update; Full weather fix (181 days) now also skips the forecast there. **Fixed on both builds:** `weather_hold_hours` read the wrong place for the game clock, so a weather could stay on; it now reads the game's date and time (address from Leonida Enhanced Edition). If the clock can't be followed, it counts 2 real minutes per game hour, so the weather keeps changing. Not tested on a console with the newer update: keep a copy of your save before you use Autosave there. **Custom radio** was silent: the player waited for VI-Patch's code in the game, which this ELF does not have. It now plays through its own speaker service, and what the player says is in our log 30 s after it starts. On the newer game update it plays on foot too, because the player can't see vehicles there. Not tested on a console. **Real Snow** got four fixes from Dynamic Weather & Seasons (kGierek): flakes use pictures the game really loads, they are gone where they land instead of bouncing, the ground cover is asked for until the game has built it, and slopes, trees and roofs get snow too. Works the same way on both builds. Not tested on a console. The web UI now shows the version of the running game, and under every patch whether it is in the game, skipped (and why), waiting for the game or off. The older build is unchanged and still supported by the same ELF.

**Rain fix and Water Sun Fix (new in v2.0.2, ELF only):** `rain_fix=1` (on): rain days really rain, from [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) by lowbit. `water_sun_fix=0` (off): the sun's path on water dims behind clouds, by [Diner0l](https://github.com/Diner0l/GTA6-Water-Sun-Fix) (GPL-3.0-or-later). Both can be switched while you play. Not tested on a console yet.

**Smooth steering 1.1 (XML and ELF):** hot-wiring gets the normal stick; before, the stick often missed the right spot with Smooth steering on.

**New in v2.0.1:** on the newer game update also Mandy replaces Lucia, No clothing and Weather fix (from the HEN Cheats Collection's port; Weather fix there is the older VI-Patch version, the season follows the game month). Smooth steering's cave moved to make room. Also there now: Sky and side-lighting fix (ViceTuner's addresses for that update), Remove Regional Censorship (the ELF looks for its code and writes only when it is found exactly once) and the game clock for `weather_hold_hours`.

**New in v2.0.0: the ELF also works on the newer game update.** It looks at the game's code when it attaches and picks the patch table of that build itself; on a build it does not know it writes nothing. On the newer update it writes a patch only where the game holds exactly the code it expects, so a wrong guess changes nothing. Mapped on the newer update: First person, Mandy replaces Lucia, No clothing, Weather fix, Close game fix, Skip intro logos, No Dark Edges, No Motion Blur, No depth of field, No lens flare, No Vignette (VI-Patch's version), PSSR sky flash fix, Weather fix Classic (Full weather fix gives the same 181-day cycle there, without the forecast skip), Smooth steering, Max Relationship, Markov weather / `weather_lock` and 120 Hz. Autosave, Max Strength / Cardio / Focus and Real Snow came there in v2.0.2. Not tested on a console with the newer update. Sources for the newer update: [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) (lowbit), [ViceTuner](https://github.com/HSgod/ViceTuner) v2.4.1 (HSgod), [gta6-sky-fix-pssr](https://github.com/Maksio2019/gta6-sky-fix-pssr) (Maksio2019), [z777za](https://github.com/z777za) (Max Relationship), [HEN Cheats Collection](https://github.com/TeeKay87/HEN-Cheats-Collection) (k4k0gh0st, TeeKay87: Mandy, No clothing, Weather fix). `PPSA38500.xml` is unchanged: it is still for the older build only.

**New in v1.0.8:** frame generation is out of the ELF (no `frame_gen` setting, nothing handed to FGNG any more). When `ps5-fg-ng.elf` runs, the ELF always waits 45 s after the game starts before it writes, and leaves FPS / 120 Hz to FGNG. This avoids the crash at the game's logo when both wrote at once.

**New in v1.0.7:** the ELF shows as **gta patch dviree** in PS5 Payload Manager's active processes (was `payload.elf`).

**New in v1.0.6:** the ELF **works beside FGNG** (frame generation, `ps5-fg-ng.elf` by Swordpdf, HSgod and Lilpez). Send `ps5-fg-ng.elf` first, then our ELF, with `frame_gen=1` in config.txt: FPS, resolution and 120 Hz are then left to FGNG, our cave patches are handed to FGNG as an XML file in `/data/ps5-fg-ng/patches/`, and the ELF waits 45 s after the game starts before it writes. Don't use Max Strength and Max Cardio together while FGNG runs (no room for FGNG's code). Also new: **better log** (clock on every line, the previous run kept in `xmlpatch-prev.log`, FGNG's own log mirrored), `pro_auto=1` turns on the PSSR sky flash fix on PS5 Pro automatically, the web UI retries its port if an old ELF still holds it, and the Autosave cave moved so FGNG's code fits.
