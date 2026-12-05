# Installing LUMN

LUMN is a granular texture engine by McEastlandAudio. It chops any sound into grains and turns them into pads, risers and atmospheres. It comes two ways: **LUMN**, an audio effect, and **LUMN Instrument**, which you play from a MIDI track like a synth. Both work in Ableton Live and most other music apps (VST3), in Logic and GarageBand on Mac (Audio Unit), and as its own app.

This copy of LUMN isn't signed by Apple or Microsoft yet, so your computer will warn you once before it installs. The steps below get you past that.

## Mac (macOS 11 or later, Apple Silicon or Intel)

1. Double-click **LUMN-0.3.0-mac.pkg**. If you got a .zip, double-click it first to get the .pkg.
2. macOS says it can't check the file for malware. That's because it isn't signed yet. Click **Done** (or **OK**).
3. Open **System Settings > Privacy & Security**. Scroll down to the message about LUMN-0.3.0-mac.pkg and click **Open Anyway**. Enter your Mac password, then click **Open Anyway** again.
   - On macOS 14 (Sonoma) or older, you can instead right-click the .pkg, choose **Open**, then click **Open**.
4. Follow the installer. It installs:
   - **VST3:** LUMN and LUMN Instrument, for Ableton Live and most music apps
   - **Audio Unit:** LUMN and LUMN Instrument, for Logic and GarageBand
   - **LUMN app:** runs on its own, in Applications

   You can untick any of these on the installer's **Customize** page.

The first time you open the LUMN app, macOS asks to use the microphone. Say **OK**, because the app grains whatever comes in through your audio input.

## Windows (10 or 11, 64-bit)

1. Double-click **LUMN-0.3.0-windows.exe**. If you got a .zip, right-click it, choose **Extract All**, then open the .exe inside.
   - Your web browser may warn about the download first. Choose **Keep** (in Edge, click **...** then **Keep**, then **Show more > Keep anyway**).
2. Windows shows **"Windows protected your PC"**. Click **More info**, then **Run anyway**.
3. Click **Yes** when Windows asks for permission, then follow the installer. LUMN and LUMN Instrument go to `C:\Program Files\Common Files\VST3`, the folder every music app checks.

## Turn it on in Ableton Live

1. Open Live's settings: **Live > Settings** on Mac, or **Options > Preferences** on Windows. Then go to **Plug-Ins**.
2. Turn on **Use VST3 Plug-in System Folders**, then click **Rescan**.
3. Both are in the Browser under **Plug-Ins > VST3 > McEastlandAudio**.
   - **LUMN** is an effect: drag it onto an audio track, a return track, or after a synth on a MIDI track.
   - **LUMN Instrument** is played from your keys: drag it onto a MIDI track, arm the track, and play.

In Logic or GarageBand, LUMN is under **Audio FX > Audio Units > McEastlandAudio**, and LUMN Instrument under **Instrument > AU Instruments > McEastlandAudio**.

## Your first pad in Ableton

1. Put LUMN on a track with some chords, a vocal or a loop, and press play. It grains the last 8 seconds of what it hears.
2. Tap **PAD** in the MOOD row, then press **HOLD** to freeze the moment and keep it ringing.
3. Turn **SIZE**, **SPRAY** and **POSITION** to move around inside the sound, and try the **LAYERS** for octaves.
4. For a riser, pick 4 bars under **RISE OVER** and press **GO** four bars before your drop.

To grain a sound file instead, switch **SOURCE** to **SAMPLE** and drop the file onto the GRAIN CLOUD. LUMN remembers the file with your set. To take it out, press **CLEAR** next to LOAD SOUND, or right-click the cloud and pick **Clear sound**. UNDO brings it back.

## Stopping the cloud

A loaded sound plays on its own, so LUMN gives you two ways to stop it, both at the top of the GRAIN CLOUD:

- **STOP:** fades the cloud and its tail out in a moment and keeps it quiet, with your sound still loaded. The button turns into **PLAY**; press it to start again.
- **FOLLOW:** on by default. The cloud plays while Live plays and fades out when you press stop in Live. Turn it off if you want the cloud to keep going with Live stopped. In KEYS mode it plays while you hold notes, whatever Live is doing.

## Play LUMN from your keys

Turn on **KEYS** (in the PITCH panel, under PLAY FROM) and your MIDI keyboard plays the cloud. Each note plays it at that note's pitch: C3 plays the sound as it is, C4 an octave up. Hold a chord for a pad. The **ENVELOPE** panel shapes each note: **A** fades it in, **D** and **S** set where it settles, and **R** is how long it fades after you let go. The sustain pedal and pitch bend work too. Turn on **MPE** if your keyboard sends it (a Seaboard or a Push 3, say), and each note bends on its own.

No keyboard handy? Press **KEYBOARD** at the bottom right and play the keys on screen with your mouse.

KEYS works best with **SAMPLE**: drop a sound onto the GRAIN CLOUD and play it like an instrument. With LIVE IN, your keys play whatever LUMN has heard in the last 8 seconds.

In Ableton Live, LUMN sits on an audio track, so the notes come from a MIDI track:

1. Put LUMN on an audio track (an empty one is fine for SAMPLE).
2. Make a MIDI track and set its **MIDI From** to your keyboard.
3. Set its **MIDI To** to the track LUMN is on, then pick **LUMN** in the box under it.
4. Set the MIDI track's **Monitor** to **In**, and turn on **KEYS** in LUMN.

To play it from a clip instead, draw the notes in a clip on that MIDI track. The info bar at the bottom of LUMN says when no notes are arriving yet.

**The easy way:** use **LUMN Instrument** instead. It's the same LUMN, made to sit on a MIDI track: put it on one, pick a sound from its **SOUNDS** list (or drop in your own file), arm the track and play. It always plays from your keys, so there's no routing to set up.

In Logic, put LUMN in a track's Audio FX, then choose a software instrument track from the **Side Chain** menu at the top of LUMN's window; that track's notes play LUMN. In the LUMN app, pick your keyboard under **Options > Audio/MIDI Settings**.

## Use a MIDI controller

Any keyboard or controller with knobs, faders or buttons can play LUMN's controls.

**Knobs that follow the plugin.** Many controllers put a plugin's first eight controls on their knobs (in Live, the knobs that follow the selected device). In LUMN those are SIZE, DENSITY, SPRAY, POSITION, PITCH, TONE, BLOOM and MIX, so they work with no setup.

**MIDI learn.** For anything else:

1. Press **MIDI** at the top of LUMN, between COPY and UNDO. Every control gets an outline.
2. Touch the control you want, then turn a knob, fader or button on your controller. The control shows its CC number.
3. Do the same for more controls, then press **MIDI** again when you're done.

You can also right-click any control and pick **MIDI Learn**. Right-click it again to **Forget MIDI**, or right-click **MIDI** to forget every knob. The knobs are saved with your set, so they come back when you open it.

MIDI learn needs the controller's MIDI to reach LUMN. In Ableton Live:

1. Make a MIDI track and set its **MIDI From** to your controller.
2. Set its **MIDI To** to the track LUMN is on, then pick **LUMN** in the box under it.
3. Set the MIDI track's **Monitor** to **In**.

In the LUMN app, pick your controller under **Options > Audio/MIDI Settings**.

Click the LUMN logo at the top left for these tips inside LUMN, with the version you have.

## Macros, drag and recording your moves

- **MACROS:** four big knobs at the bottom right, each turning several controls at once. Right-click any knob and pick **Assign to Macro** to add it; right-click a macro to change how far it moves each control. They're saved with your set and your own presets.
- **DRAG:** press play on a sound, then drag the **DRAG** box into Live's arrangement or a clip slot. It drops in what LUMN just played as an audio file. Copies also go to **Music > McEastlandAudio > LUMN Bounces**.
- **Recording your moves:** arm automation in Live (or set Logic to Latch), and turning a knob on LUMN or your controller, or holding the FREEZE pad, is written as automation, the same as turning it with your mouse.

## Updating

Install the new version the same way. It replaces the old one. If your music app was open, quit and reopen it. Your old sets and presets open with the same sound they had before.

## Uninstalling

- **Mac:** delete `LUMN.vst3` and `LUMN Instrument.vst3` from `/Library/Audio/Plug-Ins/VST3`, `LUMN.component` and `LUMN Instrument.component` from `/Library/Audio/Plug-Ins/Components`, and `LUMN.app` from Applications.
- **Windows:** **Settings > Apps > Installed apps > LUMN > Uninstall**. That removes both LUMN and LUMN Instrument.

## Why the warnings?

Apple and Microsoft show these warnings for any app that isn't signed by a registered developer. Signing LUMN would remove them:

- **Mac:** an Apple Developer Program membership ($99 a year) gives a Developer ID. LUMN's installer builder then signs it and has Apple check it ("notarization"), so it opens with a normal double-click.
- **Windows:** a code-signing certificate, bought each year from a certificate authority. Signed installers get a much milder warning, and the warning goes away once enough people have installed that version.
