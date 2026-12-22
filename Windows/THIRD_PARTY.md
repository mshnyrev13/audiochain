# Dependencies

The Windows application source in this folder is licensed under GNU AGPL version 3
(see LICENSE). This does not relicense the separate Swift/macOS implementation.

JUCE 9.0.7 is fetched from https://github.com/juce-framework/JUCE at the exact
commit ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a and used under its AGPLv3 option.
The binary package includes JUCE-LICENSE.md and JUCE.spdx.json from that commit,
which identify JUCE's bundled third-party dependencies and licences.

VST3 is a Steinberg technology. The VST3 SDK included with JUCE is used according
to the licence terms recorded in JUCE.spdx.json and its upstream source files.
No third-party audio plugins, plugin licences, virtual cable drivers, or ASIO SDK
are bundled. Users install compatible 64-bit VST3 plugins and an audio route.

Corresponding application source: the Windows folder at the release's Git commit
in https://github.com/mshnyrev13/audiochain; CMake pins the full JUCE dependency.
Build and packaging scripts are included. No modification of JUCE is needed.
