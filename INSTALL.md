# Installing LUMN

LUMN is a granular instrument by McEastlandAudio. You play it from a MIDI track like a synth, with 96 presets in six groups (PADS, KEYS, LEADS, BASSES, VOCALS and PULSES) or a sound of your own. It works in Ableton Live and most other music apps (VST3), in Logic and GarageBand on Mac (Audio Unit), and as its own app.

This copy of LUMN isn't signed by Apple or Microsoft yet, so your computer will warn you once before it installs. The steps below get you past that.

## Coming from LUMN 0.3

LUMN 0.4 is an instrument only. The old LUMN effect is replaced, so Live sets that used it open with LUMN missing. The old **LUMN Instrument** is left installed, so sets that used it still open; delete it when you no longer need it (see Uninstalling).

## Mac (macOS 11 or later, Apple Silicon or Intel)

1. Double-click **LUMN-0.4.0-mac.pkg**. If you got a .zip, double-click it first to get the .pkg.
2. macOS says it can't check the file for malware. That's because it isn't signed yet. Click **Done** (or **OK**).
3. Open **System Settings > Privacy & Security**. Scroll down to the message about LUMN-0.4.0-mac.pkg and click **Open Anyway**. Enter your Mac password, then click **Open Anyway** again.
   - On macOS 14 (Sonoma) or older, you can instead right-click the .pkg, choose **Open**, then click **Open**.
4. Follow the installer. It installs:
   - **VST3:** for Ableton Live and most music apps
   - **Audio Unit:** for Logic and GarageBand
   - **LUMN app:** runs on its own, in Applications

   You can untick any of these on the installer's **Customize** page.

## Windows (10 or 11, 64-bit)

1. Double-click **LUMN-0.4.0-windows.exe**. If you got a .zip, right-click it, choose **Extract All**, then open the .exe inside.
   - Your web browser may warn about the download first. Choose **Keep** (in Edge, click **...** then **Keep**, then **Show more > Keep anyway**).
2. Windows shows **"Windows protected your PC"**. Click **More info**, then **Run anyway**.
3. Click **Yes** when Windows asks for permission, then follow the installer. LUMN goes to `C:\Program Files\Common Files\VST3`, the folder every music app checks.

## Turn it on in Ableton Live

1. Open Live's settings: **Live > Settings** on Mac, or **Options > Preferences** on Windows. Then go to **Plug-Ins**.
2. Turn on **Use VST3 Plug-in System Folders**, then click **Rescan**.
3. LUMN is in the Browser under **Plug-Ins > VST3 > McEastlandAudio**. Drag it onto a MIDI track, arm the track and play.

In Logic or GarageBand, make a software instrument track and pick **AU Instruments > McEastlandAudio > LUMN**.

## Your first sound

1. LUMN opens in **SIMPLE**. Pick a preset from the list at the top, or press **DICE**. The **SOUNDS** row under the GRAIN CLOUD picks the built-in sound by group: PADS, KEYS, LEADS, BASSES, VOCALS or PULSES.
2. Play. Then turn the five big knobs: **COLOUR**, **MOTION**, **THICK**, **GRIT** (or **AIR** on a PAD sound) and **SPACE**. The middle is the preset as it is.
3. The eight knobs along the bottom are the FX: CUTOFF, RESONANCE, DRIVE, CHORUS, DELAY, REVERB, SHIMMER and WIDTH.
4. Press **FULL** for every control, and **SIMPLE** to go back.

**Your own sound:** press **YOUR OWN** (or **LOAD YOUR OWN**), or drop a WAV, AIFF, FLAC or MP3 onto the GRAIN CLOUD. LUMN finds the note it's in (ROOT AUTO), so it plays in tune from your keys. Set **ROOT** yourself if it guesses wrong. LUMN remembers the file with your set.

**TONE or PAD:** TONE plays the sound clean and in tune, for keys, leads and basses. PAD turns it into a moving grain cloud. Switch with **ENGINE** at the top.

No keyboard handy? Press **KEYBOARD** at the bottom right and play the keys on screen with your mouse.

## Use a MIDI controller

**Knobs that follow the plugin.** Many controllers, like the Native Instruments S49, put a plugin's first eight controls on their knobs. In LUMN those are the eight FX knobs, so they work with no setup.

**MIDI learn.** For anything else:

1. Press **MIDI** at the top of LUMN. Every control gets an outline.
2. Touch the control you want, then turn a knob, fader or button on your controller. The control shows its CC number.
3. Do the same for more controls, then press **MIDI** again when you're done.

You can also right-click any control and pick **MIDI Learn**. Right-click it again to **Forget MIDI**. The knobs are saved with your set.

LUMN sits on a MIDI track, so your keyboard and its knobs reach it directly once the track is armed. In the LUMN app, pick your keyboard under **Options > Audio/MIDI Settings**.

## Macros, drag and recording your moves

- **MACROS:** four knobs in FULL (M1 to M4), each turning several controls at once. Right-click any knob and pick **Assign to Macro** to add it.
- **DRAG:** play something, then drag the **DRAG** box into Live's arrangement or a clip slot. It drops in what LUMN just played as an audio file.
- **Recording your moves:** arm automation in Live (or set Logic to Latch), and turning a knob on LUMN or your controller is written as automation.

## Updating

Install the new version the same way. It replaces the old one. If your music app was open, quit and reopen it.

## Uninstalling

- **Mac:** delete `LUMN.vst3` from `/Library/Audio/Plug-Ins/VST3`, `LUMN.component` from `/Library/Audio/Plug-Ins/Components`, and `LUMN.app` from Applications. To remove the old 0.3 instrument too, delete `LUMN Instrument.vst3` and `LUMN Instrument.component` from the same folders.
- **Windows:** **Settings > Apps > Installed apps > LUMN > Uninstall**. To remove the old 0.3 instrument too, delete `LUMN Instrument.vst3` from `C:\Program Files\Common Files\VST3`.

## Why the warnings?

Apple and Microsoft show these warnings for any app that isn't signed by a registered developer. Signing LUMN would remove them:

- **Mac:** an Apple Developer Program membership ($99 a year) gives a Developer ID. LUMN's installer builder then signs it and has Apple check it ("notarization"), so it opens with a normal double-click.
- **Windows:** a code-signing certificate, bought each year from a certificate authority. Signed installers get a much milder warning, and the warning goes away once enough people have installed that version.
