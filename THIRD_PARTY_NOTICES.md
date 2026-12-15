# Third-party components

drONE is licensed under the GNU Affero General Public License v3.0 (see [LICENSE](LICENSE)).
It is built from source together with these components, which are compiled into the plug-ins:

| Component | Licence used | Notes |
|---|---|---|
| [JUCE 8](https://github.com/juce-framework/JUCE) | AGPLv3 | Audio plug-in framework (dual-licensed AGPLv3 / commercial; drONE uses it under AGPLv3) |
| [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) | MIT | CLAP wrapper for the JUCE plug-ins (Copyright Paul Walker and contributors) |
| [CLAP](https://github.com/free-audio/clap) and [clap-helpers](https://github.com/free-audio/clap-helpers) | MIT | CLAP plug-in API (Copyright Alexandre Bique and contributors) |
| [Steinberg VST3 SDK](https://github.com/steinbergmedia/vst3sdk) (bundled with JUCE) | GPLv3 | Dual-licensed GPLv3 / Steinberg VST3 licence; used under GPLv3, which is compatible with AGPLv3. VST is a registered trademark of Steinberg Media Technologies GmbH. |

Build and packaging tools that are not part of the plug-ins: CMake, Inno Setup (installer on Windows), NSIS (alternative
installer build on Linux), Python with NumPy, OpenCV, Pillow, ReportLab and moderngl (screenshots, manual, videos).

No fonts, samples or other media from third parties are bundled. All artwork, presets, the manual and the logo are
part of this project and licensed like the code.
