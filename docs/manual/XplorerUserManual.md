<!-- RQ-DOC-001, ADR-DOC-001 (DEC-DOC-001). Source of the PDF: change this file, then run docs/manual/tools/build_manual.py -->

# Xplorer User Manual

## Xplorer in short

Xplorer is an editor for the Oberheim Xpander and Matrix-12. It shows a whole single patch in one window. You turn a knob with the mouse, and the
synthesizer follows. You change something on the synthesizer, and the window follows.

<img alt="The window of Xplorer: the signal path on the left, the modulation matrix on the right, the display at the top" src="../assets/README.XplorerFullScreen.jpg" width="720">

With Xplorer, you can:

- see and change all the parameters of a single patch, and its whole modulation matrix;
- open and save patches as files on your computer, and back up the whole memory of the synthesizer;
- copy an envelope, an LFO, a ramp or a track to another one;
- make new sounds at random;
- move the parameters with the knobs of a MIDI controller;
- in a music program, also called a DAW: play the synthesizer from a track, automate its parameters, and find its sound again with your project.

**Xplorer makes no sound itself.** The synthesizer plays, and its audio outputs give the sound, as always. Xplorer only exchanges MIDI
messages with it.

## What you need

- **An Oberheim Xpander or Matrix-12.**
- **A MIDI interface** with at least one input and one output, connected to your computer. Many audio interfaces have both.
- **Two MIDI cables**, one for each direction. With one cable only, Xplorer can speak to the synthesizer but not hear it, or the reverse.
- **A computer**: Windows on a 64-bit PC, a Mac with Apple silicon, or Linux on a 64-bit PC. A screen of 1920 x 1080 or more is better.
- **For the plugin**: a DAW that accepts VST3 instruments.

Xplorer was tried with a real Xpander, as an application and as a plugin in FL Studio and in Cubase. It is made for the Matrix-12 too, but its
author does not own one, so it was not tried there. The versions for macOS and Linux are built and checked by automatic tests: **macOS is still experimental**.
Please report what does not work.

## Application or plugin?

Xplorer comes in two forms. They have the same panel and edit the same sounds.

- **The application** starts by itself, like any other program.
- **The plugin** lives inside your DAW, on a track, like a virtual instrument.

| You want to... | Use |
|--------|---|
| Make or change sounds, without any other music program | Application |
| Back up the synthesizer, or get all its patches as files | Application |
| Play from another keyboard, or move the parameters with the knobs of a controller, without a DAW | Application |
| Record notes on a track and have the synthesizer play them | Plugin |
| Automate the filter or any other parameter in a song | Plugin |
| Find the sound of the synthesizer again when you open a song | Plugin |

**Use one at a time.** On Windows, a MIDI port usually belongs to one program at a time. If the application is open, the plugin may not
reach the synthesizer, and the reverse.

## Installation

Download Xplorer from its [releases page](https://github.com/xplorer2716/XplorerEditor/releases/latest). Take the file for your computer whose
name ends in `release.zip`:

| Your computer | File |
|---|---|
| Windows | `windows-x64-release` |
| Mac with Apple silicon | `macos-arm64-release` |
| Linux | `linux-x64-release` |

Open the `.zip` file and copy its content to a folder of your choice. It holds the application, the plugin `Xplorer.vst3` and this manual.

Xplorer is free and does not have a paid certificate. Your system therefore shows a warning at the first start. This is expected.

### Windows

- **Application**: double-click `Xplorer.exe`. If you see *Windows protected your PC*, click **More info**, then **Run anyway**.
- **Plugin**: copy `Xplorer.vst3` into `C:\Program Files\Common Files\VST3`. Then ask your DAW to scan its plugins again.

### macOS

- **Application**: open `Xplorer.app`. macOS blocks it. Open **System Settings > Privacy & Security**, go to the bottom, and click
  **Open Anyway**.
- **Plugin**: copy `Xplorer.vst3` into the folder `Library/Audio/Plug-Ins/VST3` of your home folder. macOS also blocks it, without asking.
  Open the program **Terminal**, paste this line, and press Enter:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Xplorer.vst3
```

Then ask your DAW to scan its plugins again.

### Linux

- **Application**: allow the file `Xplorer-...-x86_64.AppImage` to be run as a program, in its properties, then double-click it. If nothing
  appears, start it from a terminal with the option `--appimage-extract-and-run`.
- **Plugin**: copy `Xplorer.vst3` into the folder `.vst3` of your home folder. Then ask your DAW to scan its plugins again.

## Prepare the synthesizer

### Connect the cables

![Cable 1 goes from the MIDI OUT of the synthesizer to the IN of the interface, cable 2 from the OUT of the interface to the MIDI IN of the synthesizer](images/cables.svg)

The rule is simple: **an OUT always goes to an IN**.

- **Cable 1**: from **MIDI OUT** of the synthesizer to an **IN** of your interface. The synthesizer speaks.
- **Cable 2**: from an **OUT** of your interface to **MIDI IN** of the synthesizer. The synthesizer listens.

### Check the MIDI settings of the synthesizer

On the synthesizer, go to **MASTER PAGE / MIDI**:

| Page | Setting | Value |
|---|---|--------|
| ENABLES | SYSTEMX | Selected: Xplorer uses these messages for everything |
| ENABLES | PATCH | Selected: Xplorer can change the patch |
| ENABLES | ECHO | Not selected |
| CHANNEL | | A channel from 1 to 16, for example 1. Choose the same one in Xplorer |

A switch at the back of the synthesizer protects its memory. Turn the protection off when you want to store or restore sounds.

### Back up your sounds first

**Several commands of Xplorer replace a patch in the memory of the synthesizer**: see [What replaces a patch](#what-replaces-a-patch). Before your
first tries, set up the application as explained below, then choose **Tools > Backup/Restore... > Backup all data**. You get a file with
all your single and multi patches. Keep it.

It takes about 20 seconds. The display counts the patches received, then a message gives the name of the file: the backup is done only
then. If the synthesizer sends nothing for 10 seconds, Xplorer gives up and says so. The most common cause is SYSTEMX, which the
synthesizer can turn off when it is switched on or reset.

## Understand the MIDI ports

This is the part where most people get lost. Take two minutes to read it: the rest is easy afterwards.

### What is a port?

A **MIDI port** is a door of your computer. MIDI messages come in or go out through it. An **input port** only lets messages in, and an
**output port** only lets them out. Your MIDI interface adds its own ports to your computer, often with the name of its brand.

A MIDI message is a small order, such as "play this note" or "open the filter". It is never a sound.

### Input for whom?

The words IN and OUT depend on who is speaking. Xplorer speaks **from the point of view of the computer**:

- **Synth output** is the way *out* of the computer. It leads to the **MIDI IN** of the synthesizer.
- **Synth input** is the way *into* the computer. It comes from the **MIDI OUT** of the synthesizer.

So the word changes at each end of the same cable. This is normal.

### The three ports of Xplorer

| In Xplorer | What it does | Connected to | Where |
|---|---|---|---|
| **Synth output** | Xplorer speaks to the synthesizer | MIDI IN of the synthesizer | Application and plugin |
| **Synth input** | Xplorer listens to the synthesizer | MIDI OUT of the synthesizer | Application and plugin |
| **Automation input** | Xplorer listens to you | Your keyboard or controller | Application only |

**You need both Synth output and Synth input.** Without the first one, nothing that you do reaches the synthesizer. Without the second one, Xplorer sees
neither the sound of the synthesizer nor what you change on its panel. They can be on two different MIDI interfaces.

**The Automation input is optional.** Use it to play the synthesizer from another keyboard, or to move the parameters with a controller.
Otherwise, leave it on "(none)".

The plugin has no Automation input: your DAW already receives your keyboard and gives its notes to the plugin.

### Which name is which?

Your computer gives a name to each port. Here is an example with a MIDI interface, the MIDISPORT 2x4, and a keyboard connected by USB, the
Keystation 61. **Your names will be different**, but you will find the same kinds:

| Name in the list | What it is | Choose it for |
|---|---|---|
| MIDISPORT 2x4 Out A | The MIDI OUT socket of the interface, where cable 2 is | Synth output |
| MIDISPORT 2x4 In A | The MIDI IN socket of the interface, where cable 1 is | Synth input |
| MIDISPORT 2x4 Out B, In B... | The other sockets of the interface | Nothing |
| Keystation 61 | The keyboard, by its USB cable | Automation input |
| Microsoft GS Wavetable Synth | A small synthesizer inside Windows | Nothing |

If you do not know which name is the right one, unplug the USB cable of the device and look at the list again: its names are gone.

### The channel

Several instruments can share one cable. Each message therefore has a **channel**, a number from 1 to 16, like the channel of a television. The
**MIDI channel** of Xplorer must be the same as the one of the synthesizer.

## Set up the application

![In the application, your keyboard goes to the Automation input, and the Synth output and the Synth input go to the synthesizer](images/ports-application.svg)

1. Close your DAW and any other program that uses MIDI.
2. Start Xplorer.
3. Open **Tools > Settings**, or press Ctrl+G. The page **MIDI** is shown.
4. In **Synth output**, choose the port that leads to the synthesizer.
5. In **Synth input**, choose the port that comes from the synthesizer.
6. Choose the **MIDI channel** and the **Synth type**, Xpander or Matrix-12.
7. Click **OK**.

<img alt="The MIDI settings of the application, with a keyboard as Automation input" src="images/settings-application.png" width="420">

Xplorer now selects, on the synthesizer, the patch whose number is on its own display, 99 the first time. It reads this patch, and the window
shows its sound. Xplorer remembers your choices for the next start.

To check that Xplorer speaks to the synthesizer, open **Help > About...**: a message appears on the display of the synthesizer.

### The three lights

Three small lights are at the right, under the display. One brightens each time a message passes:

| Light | Port |
|---|---|
| Green, on the left | Automation input |
| Blue, in the middle | Synth input |
| Red, on the right | Synth output |

### Play from another keyboard

1. Open the settings again.
2. In **Automation input**, choose the port of your keyboard.
3. Click **OK**, then play: the synthesizer sounds.

If you have no keyboard at hand, use **Tools > Piano keyboard**.

### Move the parameters with a controller

If your controller has knobs, the **MIDI automation table** of the same page links each parameter to a knob. On the line of the parameter, choose
the number that the knob sends, called CC. For example: VCF FREQ with CC 1, VCF RES with CC 2.

- To remove a link, choose **None**: press the key N in the list to reach it quickly.
- **Reset all to unassigned** removes all the links.
- **Export as HTML** writes the table to a page that you can print, for a concert for example.
- All the parameters can be moved this way, except the modulation matrix.
- One CC can move several parameters. Avoid it for parameters that are on different pages of the synthesizer: see
  [The pages of the synthesizer](#the-pages-of-the-synthesizer).

### Another way: a DAW with the application

The plugin is the simple way to use Xplorer with a DAW. If yours does not accept VST3 plugins, you can link it to the application with a **virtual MIDI
cable**: a small program that gives your computer an output port and an input port, joined together.

- **Windows**: install [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html) or [LoopBe1](http://www.nerds.de/en/loopbe1.html).
- **macOS**: turn on the IAC Driver in Audio MIDI Setup.
- **Linux**: use the virtual MIDI ports of ALSA.

In your DAW, choose this cable as the MIDI output of the track. In Xplorer, choose the same cable as **Automation input**. The notes of the track
play the synthesizer, and its CC move the parameters of the automation table.

## Set up the plugin

![In a DAW, the track gives its notes to Xplorer, which opens the ports of the synthesizer itself](images/ports-plugin.svg)

The plugin is an instrument: you put it on a track, as you would do with a virtual synthesizer. But the sound comes from the Xpander, not from the
DAW. To hear it in your mix, connect the audio outputs of the synthesizer to your audio interface, and record them on an audio track.

**The plugin opens the MIDI ports of the synthesizer itself.** It does not go through the MIDI settings of your DAW. The DAW must therefore leave
these two ports alone. If it uses them, Xplorer tells you that a port "is not available".

### In every DAW

1. In the MIDI settings of the DAW, turn off the input and the output that are connected to the synthesizer. Keep your other keyboards on.
2. Add Xplorer to a track, as an instrument, and open its window.
3. Click the last button under the display, the round MIDI plug: the settings open.
4. Choose the **Synth output**, the **Synth input**, the **MIDI channel** and the **Synth type**, then click **OK**.
5. Go to a patch, with the arrows for example: Xplorer reads it from the synthesizer.
6. Play on the track: the synthesizer sounds.

<img alt="The MIDI settings of the plugin: there is no Automation input" src="images/settings-plugin.png" width="420">

These settings are saved with your project, together with the whole sound.

### FL Studio

1. Open **Options > MIDI Settings**.
2. In the list **Input**, select the port of the synthesizer and turn off **Enable**.
3. In the list **Output**, leave the port of the synthesizer without a port number.
4. Open **Options > Manage plugins**, click **Find installed plugins**, then add Xplorer to the **Channel rack**.

### Cubase

1. Open **Studio > Studio Setup > MIDI Port Setup**.
2. Deactivate the input and the output of the synthesizer.
3. Add an instrument track, and choose Xplorer as its instrument.

The names of the menus can differ with the version of your DAW.

### When you open a project

Your project holds its own sound. The synthesizer may have changed since. So Xplorer reads, from the synthesizer, the patch with the number of the
project, and compares both. If they are the same, you see nothing. If they differ, Xplorer asks:

| Button | What happens |
|---|-------|
| **Use the synthesizer's** | The sound of the synthesizer replaces that of the project |
| **Send the project's** | The sound of the project goes to the synthesizer, **and replaces this patch in its memory** |
| **Later** | Nothing changes. The window shows the sound of the project, the synthesizer keeps its own |

Xplorer never sends the sound of the project without asking. A sound that you were editing on the synthesizer and did not store is lost, since the
synthesizer changes its patch.

### Play, record and automate

- **Notes**: Xplorer sends the notes, the pitch bend, the pressure and the controllers of the track to the synthesizer, on its own MIDI channel.
- **Automation**: turn a knob in the window of Xplorer while the DAW records its automation. The DAW finds 207 parameters, with the names of
  the display: each envelope, LFO, ramp and track has its own, whatever the window shows, and so has the amount of each line of the matrix.
- **Go easy**: automate few parameters at the same time. See [Notes that sound late](#notes-that-sound-late).
- **Export**: the synthesizer plays in real time. Record its audio on a track before you export your song: a fast export cannot play it.
- **One plugin for one synthesizer**: a second Xplorer on the same output says that it is already used, and sends nothing.

### What differs from the application

The plugin has no menus: the buttons under the display do the work. It has no backup and no piano keyboard: use the application for them.

- **Size**: drag the corner of the window. It comes back with the project.
- **Name**: double-click the display to rename the patch.
- **About**: right-click the background of the panel.
- **Colours and randomizer**: shared with the application.

## First steps

### Find your way in the window

The window follows the path of the sound, and each block has its own colour:

- **VCO1, VCO2 and FM**: the two oscillators and the way one moves the other;
- **VCF/VCA**: the filter and its 15 modes, then the volumes;
- **ENV, LFO, RAMP and TRACK**: the envelopes, the slow oscillators, the ramps and the tracking generators. There are several of each: click **ENV 3**, for
  example, to show the third envelope;
- **LAG**: the glide;
- **MOD MATRIX**: the 20 modulations. Each line says which source moves which destination, and how much. A destination accepts 6 sources at most.

Leave the mouse on a knob or on a button such as LFO 2: the lines of the matrix that concern it light up.

The green display shows the number and the name of the patch, then the last parameter that you moved.

### The buttons under the display

![The buttons under the display, here in the plugin](images/buttons-plugin.png)

From left to right:

| Button | What it does |
|-----|------|
| Arrow to the left, arrow to the right | Previous patch, next patch |
| Arrow to a line | Go to a patch: type its number |
| Dice | Make a random patch |
| Folder | Open a file |
| White disk | Save the patch as a file on your computer |
| **Red disk** | Store the patch **in the memory of the synthesizer** |
| Two turning arrows, in the plugin only | Read the patch of this number from the synthesizer again |
| MIDI plug | Settings |

### Choose a sound

Use the arrows, or go to a patch by its number, from 0 to 99. You can also choose it on the synthesizer.

**Xplorer does not ask before it leaves a patch.** If you have changed the sound and want to keep it, store it or save it first.

### Change a sound

- Drag a knob up or down.
- Double-click a knob to type an exact value.
- Leave the mouse on a knob and press a key of the number row: the knob jumps to a preset value. See [Preset values](#preset-values-from-the-number-row).
- To copy an envelope, an LFO, a ramp or a track, right-click its button, such as **ENV 1**, and choose **Copy Page**. Then right-click another one
  and choose **Paste Page**. Ctrl+C and Ctrl+V do the same.
- Double-click the display to change the name of the patch.

### Keep your sound

What you change is **temporary** until you store it. There are two places, and they are not the same:

- **In the synthesizer**: click the red disk, or press F10, and choose the number. The patch in that place is replaced.
- **On your computer**: click the white disk, or press Ctrl+S. You get a file that you can open later.

In a DAW, the sound is also saved with your project.

### What replaces a patch

The synthesizer cannot receive a whole patch without writing it into its memory. These commands therefore **replace a patch that you may want to keep**:

| Command | Replaced patch, in the application | Replaced patch, in the plugin |
|---|---|---|
| **New** | The default patch number, 99 | Not in the plugin |
| **Open** a file, **Randomize** | The default patch number, 99 | 99 in a new plugin. Once a project is reopened: the number of the project |
| **Rename** | 99 | 99 |
| **Store** | The number that you choose | The number that you choose |
| **Send the project's** | Not in the application | The number of the project |
| **Restore all data**, or **Open** with a bank file | All of them | All of them |

The good habit: **keep the patch 99 as a scratch patch**, never put there a sound that you like, and store your good sounds elsewhere. In the application, you can choose another
number with **Default patch number**, in the settings. In the plugin, store your sound at 99 before you save the project: the project then uses this number.

## The menus of the application

Most commands have a key. On a Mac, use Cmd in place of Ctrl.

### File

| Command | Key | What it does |
|------|---|-------------|
| New | Ctrl+N | Loads a simple sound, the basic patch "Oberheim", to start from |
| Open | Ctrl+O | Opens a SysEx file. With a bank, Xplorer asks before it sends it to the synthesizer |
| Save | Ctrl+S | Saves the patch as a file |
| Exit | | Closes Xplorer |

You can also drag a file from your computer and drop it on the window.

### Patch

| Command | Key | What it does |
|------|---|-------------|
| Previous, Next | F5, F6 | Same as - and + on the synthesizer |
| Go to patch... | F7 | Asks for a number and goes there |
| Randomize | F8 | Makes a new patch at random, named RANDOM. The [randomizer page](#the-randomizer-page) says what may change |
| Rename | F9 | Changes the name of the patch, not that of the file |
| Store | F10 | Writes the patch into the memory of the synthesizer |
| Synchronize | F12 | Reads the patch of this number from the synthesizer again, for example after a cable was unplugged. Your changes that are not stored are lost |

### View

Five sizes, from **1x** to **2x**, and **Full screen**. The panel stays sharp at any size.

### Tools

| Command | Key | What it does |
|------|---|-------------|
| Settings | Ctrl+G | Opens the [settings](#the-settings) |
| Single patches... | | Gets all the single patches, from the synthesizer or from a bank file, and writes one file for each into a folder |
| Backup/Restore... | | Saves the whole memory of the synthesizer, single and multi patches, into a file, or sends it back |
| Tune Request | F4 | Asks the synthesizer to tune itself |
| Piano keyboard | | Opens a small keyboard. Play with the mouse, or with the keys of your computer that are printed on it |
| Test display | | Shows all the characters of the display |

A whole bank takes about half a minute to send. The display counts the patches; wait for the end before you go on.

### Help

| Command | Key | What it does |
|------|---|-------------|
| Xplorer help | F1 | Opens this manual in your web browser |
| Check for new releases, Go to website | | Open these pages in your web browser |
| About... | | Shows the version, and sends a message to the display of the synthesizer |

### Preset values from the number row

Put the mouse on a knob, without a click, and press a key of the number row, at the top of your keyboard. This works in the plugin too, if your DAW
lets the keys through.

The leftmost key is the minimum, and the last one the maximum. On a knob that goes both ways, such as a detune or a modulation amount, one more key is used and the middle
key gives exactly zero.

The **FREQUENCY** knobs of the two oscillators follow musical intervals:

| Key | Interval | Semitones |
|---|---|---|
| 1st | Root | 0 |
| 2nd | Major third | 4 |
| 3rd | Fifth | 7 |
| 4th | Octave | 12 |
| 5th, 6th, 7th | Octave and third, octave and fifth, two octaves | 16, 19, 24 |
| 8th, 9th, 10th | Two octaves and third, two octaves and fifth, three octaves | 28, 31, 36 |

So, with VCO1 on its root, the 3rd key on the frequency of VCO2 sets it a fifth above: a classic start.

What counts is the place of the key, not what is printed on it. On a French keyboard, the keys are `& é " ' ( - è _ ç à`.

## The settings

Open them with **Tools > Settings**, with Ctrl+G, or with the MIDI plug under the display. **OK** keeps your changes, **Cancel** drops them.

### The MIDI page

The ports and the channel are explained in [Understand the MIDI ports](#understand-the-midi-ports), and the automation table in
[Move the parameters with a controller](#move-the-parameters-with-a-controller).

- **Synth type**: Xpander or Matrix-12.
- **SysEx transmit delay (ms)**: the time between two messages, in thousandths of a second. Keep 30 as long as everything works. On a Matrix-12, you may
  need more, up to 100. Below 10, the synthesizer can hang, because it receives more than it can handle.
- **Default patch number**, in the application only: the patch that Xplorer reads when it starts, and the one that New, Open and Randomize replace. 99 is
  a good choice.
- **Smart all notes off**: ends the notes before a change of patch, so that none stays stuck.

### The user interface page

<img alt="The colours in the settings" src="images/settings-colours.png" width="420">

Choose the colour of the knobs, tick boxes and other controls, with **Knob LED colour**, and the colour of each of the eight blocks. The panel changes at once behind
the window, so that you can judge. **Reset to defaults** brings back the first colours.

### The randomizer page

<img alt="The randomizer in the settings" src="images/settings-randomizer.png" width="420">

A patch made fully at random is often silent. This page keeps some parts under control. **Free** means "at random, without a limit".

**VCO frequency**: the interval between both oscillators.

- **SameNote**: both on the same note.
- **Third, Fifth, Seventh, Octave, Ninth, Eleventh...**: VCO2 is this interval above VCO1.

**VCO detune**: **Digital** is very slight, for a clean sound. **Analog** is wider, for a thick one.

**VCA2 envelope**: the shape of the volume. This is what makes a random patch playable.

- **Organ**: starts and stops with the key.
- **Strings**: slow start and slow end.
- **Percusive**: a short sound, which stops with the key.
- **Percusive with release**: the same, but it rings after the key.

**VCO2 random**: tick **FM**, **Noise** and **Sync** to allow them. Remove the ticks if the results are too harsh.

**Matrix random**: tick what may change in the modulation matrix: **Amount**, **Quantize**, and **source & dest.** Without the last one, your
modulations stay in place and only their strength changes.

**Randomize all** sets everything on this page back to random. It does not make a patch: use the dice, or F8.

### The logging page

Xplorer can write what it does to a file, to help find a fault. Leave **Log severity** on **Off** in normal use. If we ask you for a log, choose
**Verbose**, tick **Log MIDI I/O**, do what goes wrong, then send the file. **Browse...** chooses its folder.

## The pages of the synthesizer

This chapter explains why the Xpander and the Matrix-12 cannot follow everything at once. Read it if you automate parameters.

### Pages and sub-pages

The synthesizer sorts its parameters into **pages**, and some pages into **sub-pages**. On its panel, you change the page with the buttons
**PATCH PAGE SELECT**, and the sub-page with the buttons **PAGE 2**.

Xplorer must do the same. To change a parameter, it first asks the synthesizer for the right page, then sends the value. This happens each time, whether you
turn a knob with the mouse, with a controller or by automation.

An example. You move the frequency of the filter, then the delay of ENV 1. They are not on the same page. So Xplorer sends:

1. the page of the filter;
2. the frequency;
3. the page of ENV 1, first sub-page;
4. the delay.

As long as you stay on the same page, the messages 1 and 3 are not needed.

### Why it matters

**The synthesizer changes its page slowly**, and Xplorer cannot make it faster. If it receives too many changes of page in a short time, it may miss some of
them. A value can then land on the wrong page, thus on another parameter.

This mostly happens when two parameters of **different pages** move at the same time. So:

- do not give the same CC to parameters of different pages;
- in a DAW, do not automate many parameters of different pages together;
- if values go wrong, choose a longer **SysEx transmit delay (ms)**, then synchronize.

### Notes that sound late

Xplorer is an editor. It does not promise to follow your hand during a concert. Each move of a knob is sent as a series of messages, and the
synthesizer handles them while it plays. If notes follow each other very quickly, as in a fast arpeggio, some may sound late while a knob moves. The
further and the faster it moves, the more messages there are.

**To change the sound while you play, use the modulations of the synthesizer.** They are made for this. In the matrix, give the parameter a source such as
a lever, a pedal, the pressure or an LFO. The synthesizer then does it by itself, without any message.

If you prefer automation, send less: fewer points, slower or shorter moves, steps rather than curves, and few parameters at the same time. A longer
transmit delay also sends fewer messages, but the sound then follows the knob less closely.

## Something does not work

### I turn a knob, and the synthesizer does not change

1. Is the **Synth output** chosen, and does the red light brighten when you turn the knob?
2. Does cable 2 go from the OUT of the interface to the MIDI IN of the synthesizer?
3. Is SYSTEMX selected on the synthesizer?

### I change something on the synthesizer, and Xplorer does not follow

1. Is the **Synth input** chosen, and does the blue light brighten?
2. Does cable 1 go from the MIDI OUT of the synthesizer to the IN of the interface?
3. Is SYSTEMX selected on the synthesizer?

If neither direction works, the two cables or the two ports are probably exchanged.

### The patch does not change when I choose it

Check that PATCH is selected on the synthesizer, and that the MIDI channel is the same on both sides.

### The window and the synthesizer do not have the same sound

Choose **Patch > Synchronize**, or click the two turning arrows in the plugin. If it comes back, choose a longer **SysEx transmit delay (ms)**.

### The plugin says that a port "is not available"

Another program uses this port, most often the DAW itself, or the interface is not connected. Turn the port off in the MIDI settings of the DAW, close the
application Xplorer, check the interface, then choose the port again in the settings of the plugin.

### The plugin says that an output "is already used by another Xplorer plugin"

There are two Xplorer in your project for one synthesizer. Remove one of them.

### The plugin says that "The synthesizer did not answer"

Your project is open and its sound is safe. Check that the synthesizer is on, and both cables. Then synchronize, or send the sound with the red disk.

### The notes of my track do not sound

1. Is the **Synth output** chosen in the settings of the plugin?
2. Is the **MIDI channel** that of the synthesizer?
3. Is the volume of the synthesizer up, and are its audio outputs connected?

### A sound was replaced in the synthesizer

See [What replaces a patch](#what-replaces-a-patch). If you have a backup, **Extract all single patches from file** takes out each patch, and you can open the one
that you lost.

### I still need help

Look at the [questions and problems already reported](https://github.com/xplorer2716/XplorerEditor/issues), or write a new one. Give your system, your DAW, your
synthesizer, and the version of Xplorer: you find it in the window About. News are on the
[website of Xplorer](https://xplorer2716.github.io/XplorerEditor.site/).

## Glossary

**Automation**
: Movements of a control that the DAW records and plays again with the song, or that a controller sends.

**Bank**
: File with all the patches of the synthesizer.

**CC**
: Control change: the MIDI message of a knob, a wheel or a pedal. Each one has a number.

**Channel**
: Number from 1 to 16 in a MIDI message. An instrument only listens to its own channel.

**DAW**
: Music program that records and arranges, such as FL Studio or Cubase.

**MIDI**
: Language of electronic instruments. It carries orders, such as notes, but no sound.

**Modulation matrix**
: List of the sources that move the parameters by themselves, inside the synthesizer.

**Page**
: Group of parameters of the synthesizer. It handles one page at a time.

**Plugin**
: Program that works inside a DAW. VST3 is the kind of plugin that Xplorer is.

**Port**
: Door of the computer for MIDI messages, in one direction only.

**Single patch**
: One sound of the synthesizer. There are 100, from 0 to 99. Xplorer edits single patches; it only backs up the multi patches, which combine them.

**SysEx**
: System exclusive: messages that only one model of instrument understands. Xplorer uses them for everything that belongs to the synthesizer.

---

Xplorer is free software under the [GNU AGPL version 3](https://github.com/xplorer2716/XplorerEditor/blob/main/LICENSE). It is provided "as is", without
warranty of any kind. In no event shall the authors be liable for any claim or damage that comes from its use. Any dispute in which the author
is a party is settled under the laws of France. Oberheim and the other names belong to their owners; Xplorer is not made by Oberheim.
