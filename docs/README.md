# PicoRecorder Configurator 1.15.5

A recorder-only web app with built-in **Bressan Alto · A440** and **1740 Traverso**, local sample import and offline playback. It runs separately from the Mac Local Configurator and the shared OpenPipe Configurator.

## Play

1. Open the [PicoRecorder Configurator](https://gubbledenut.github.io/PicoRecorder_2026/) in Chrome after the site has been published.
2. Connect your recorder with a USB data cable. Select **Connect MIDI** and allow MIDI and SysEx. For Bluetooth, use a paired MIDI port or **Connect Bluetooth** where available.
3. Only responding PicoRecorders appear in the device selector. Select yours if more than one is listed.
4. Turn on **Speaker**. The default is **Bressan Alto · A440** with drone muted, Alto F4 and A4 at 440 Hz. The connection line shows the active mode on supported instruments. Expand **Activation** to change Touch or Breath and choose **Apply** or **Set as default**.
5. Select a preset to change the base pitch. Playback pitch follows supported octave and semitone switches. Tuning and imported banks affect browser playback only. Use the recorder panels for button assignments, fingerings, sensors and other settings supported by the connected firmware.

## Personal recordings

Expand **Import samples** in the local sample library to access the file and folder controls. **Link folder** reads an original folder and its subfolders with read-only access. Choose a dedicated sample folder. The browser remembers file handles and mapping data, while the selected bank is decoded into memory for playback. It does not store a second audio library. Use **Reconnect / rescan** to grant access again or pick up edits. **Unlink folder** removes the reference and leaves the files untouched.

When persistent linking is unavailable, **Use folder for session** or **Use files for session** reads the selection until you close or reload the page. On iPhone, open the published page in Web MIDI Browser and permit SysEx. Folder selection depends on the browser and file provider.

For a separate offline copy, choose **Import folder** for a simple SFZ bank with its audio files, or **Import files** for labelled recordings such as F4.wav or 65.wav. Import the folder containing all referenced subfolders. SFZ includes, macros and advanced sampler features are unsupported. Decoding depends on browser support. Choose **Configurator sounds** under Source to return to the built-in banks.

For imports, the browser stores copies in IndexedDB on this device. The app does not upload them or edit the originals. Import again after editing the source recordings. Removing a bank, clearing site data or browser storage eviction can remove these copies. Keep the originals.

Wait for **Offline ready** before disconnecting. Install the app from Chrome where supported. Open it again at the same address in the same browser profile. MIDI and Bluetooth support depend on the device and browser.

## Hosting and development

Publish the main branch's /docs directory using GitHub Pages. For local testing, run `python3 -m http.server 8746 --bind 127.0.0.1 --directory docs` from the repository root and open http://127.0.0.1:8746/. Run `node tests/recorder.js` to exercise simulated recorder messages. Change the cache version in offline-worker.js when updating assets.

## Credits

Bressan Alto recorder samples from [The Bate Collection, University of Oxford](https://www.bate.ox.ac.uk/soundfonts). The 32 recordings were retuned to A440, level matched and looped. The optional drone uses the Traverso drone sample. The software licence does not cover these recordings. Confirm redistribution terms before publishing.

Adapted from OpenPipe 2026 and Local Configurator by David Jacobs, based on OpenPipe by Xulio Coira and OpenPipe Labs and Teensycorder by Michael Koopman of KOOP Instruments. 1740 Traverso recordings by Itai Weissman of [Dgtal Revival](https://www.dgtalrevival.com/), used with permission. See the [project credits](../README.md#credits-and-attribution) and [OpenPipe sample sources](https://github.com/Gubbledenut/openpipe-chanter-2026/tree/main/samples).
