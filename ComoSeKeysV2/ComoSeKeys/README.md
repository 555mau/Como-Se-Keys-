# Como Se Keys (BbyTeared Tech)

A piano VST3 for FL Studio on Windows. You install nothing: GitHub builds it for you.

## Build it
1. Unzip this file.
2. On github.com click **New repository**, name it anything, choose **Private**, create it.
3. Click **uploading an existing file**. Open the unzipped `ComoSeKeys` folder, select
   **everything inside it** (including the `.github` folder) and drag it in. Click **Commit changes**.
4. Open the **Actions** tab and wait for the green check (roughly 5 to 15 minutes).
5. Click the finished run and download **ComoSeKeys-Windows-VST3** under Artifacts.
6. Unzip it and copy the whole `Como Se Keys.vst3` folder to `C:\Program Files\Common Files\VST3`
7. In FL Studio: Options > Manage plugins > **Find installed plugins**, then add Como Se Keys
   as an instrument in the Channel Rack.

No run in the Actions tab? The `.github` folder did not upload. Use **Add file > Create new file**,
name it `.github/workflows/build.yml`, paste in that file's contents and commit.

If the build fails, open the red step, copy the error text and paste it back to me.

## Controls
- Arrows or the piano button: choose among 13 instruments (6 modelled, 7 from your one-shots;
  Dice Chord plays a minor 7th chord on each key)
- Layers button: adds a soft octave above
- Gear: velocity curve, stereo width, intro sound, stop all notes
- Knobs: drag up/down, double-click to reset
- Drag the bottom-right corner to resize
- The intro sound plays the first time each instance's window opens

## Good to know
- The piano is synthesized from a model; the Dice sounds are your one-shots, repitched. It is not as realistic as Pianoteq.
- Built with JUCE 8, which has its own license (AGPLv3 or a JUCE license). Check juce.com before selling.
- `Tests/` holds the offline sound-engine test; you do not need to run it.
