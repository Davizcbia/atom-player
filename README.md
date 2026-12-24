<p align="center"><img src="docs/images/shell-anim.gif" width="720" alt="Atom Player"></p>

<h1 align="center">Atom Player</h1>

<p align="center">
  Turns the cover of the song you are playing into a 3D cloud of 600,000 particles that moves with the music.<br>
  把正在播放的歌曲封面变成 60 万颗粒子组成的立体画面，跟着音乐律动。
</p>

<p align="center">
  <a href="#english">English</a> · <a href="#中文">中文</a> · <a href="../../releases">Download / 下载</a>
</p>

---

## English

Atom Player is a small Windows app for the second screen, the TV or the wall behind your desk. While you listen to music in **Apple Music, Spotify or another music program**, it takes the album cover, estimates its depth with a neural network, rebuilds it as a 3D particle cloud and stages it in 36 scenes inspired by the real-time visuals of large concert shows: tunnels of light, exploding spheres, nets of glowing glass orbs, galaxies, domes, aurora and more. Everything is rendered live on the GPU and reacts to the beat.

<p align="center"><img src="docs/images/form-anim.gif" width="49%"> <img src="docs/images/nodes-anim.gif" width="49%"></p>

### Features

- **Cover to 3D.** The cover's depth is estimated on your PC (Depth Anything V2 Small via ONNX Runtime). If the cover has a clear subject (a person, a creature, an object), the particles flow around it as if it were solid; scenes that need a subject are only used when one is found.
- **Follows the music.** It listens only to the music app (never the microphone, never the whole computer), finds the beat, the kick and the snare, the builds and the drops, and changes scenes on the downbeat. Nothing is recorded or saved.
- **36 scenes,** chosen automatically to suit the genre (hard bass music, dance, soft music, bands), at random or in order. Turn each one on or off in the side panel.
- **Lettering and logos.** The title on the cover is read and can stand in for a missing subject. If you want, the artist's logo is looked up on free public sources and woven into the show; without one, the artist's name is written in particles.
- **Looks right on any screen.** HDR, wide colour (P3) and 10-bit output are detected automatically. Frame rate (60 / 120 / 240 / match the screen), particle count and sharpness can be set in the side panel; with no music it drops to 60 fps to save power.
- **Follows the common music programs:** Apple Music, AM Player, iTunes, Spotify, NetEase Cloud Music, QQ Music, KuGou, Kuwo, TIDAL, Amazon Music, Deezer, YouTube Music (desktop app), Windows Media Player, foobar2000, MusicBee, AIMP, Winamp. Only the one that is playing is listened to. Browsers are left out on purpose. So far only Apple Music has been tested with real songs; the others were tested with stand-ins.
- **Missing covers.** If the program gives no cover, it is looked up by title and artist (Apple's public store search, then Deezer's). Without a result the title itself becomes the picture.
- **Wallpaper for a while.** `Ctrl+Alt+W` puts the show behind your desktop icons and takes it back; your own wallpaper is not changed.
- **An easter egg.** Play the original "I'll Come Runnin'" by ILLENIUM: a space scene modelled on the live show, drawn entirely by shaders in real time and kept in time with the song.
- **Camera.** It sways gently and stays nearly in front of the subject. Drag with the mouse to look around (it eases back by itself), scroll to zoom.

### Screenshots

| | |
|---|---|
| ![Exploding sphere](docs/images/shell.jpg) | ![Glass orbs](docs/images/nodes.jpg) |
| ![Field lines](docs/images/field.jpg) | ![Galaxies](docs/images/galaxy.jpg) |
| ![Dome](docs/images/dome.jpg) | ![Light speed](docs/images/warp.jpg) |
| ![Cover wall](docs/images/screens.jpg) | ![Side panel](docs/images/panel.jpg) |
| ![Easter egg, first drop](docs/images/egg-1.jpg) | ![Easter egg, second drop](docs/images/egg-2.jpg) |

*All covers in these pictures were drawn for this page (see `demo/`).*

### Requirements

- Windows 10 or 11, 64-bit
- A DirectX 11 graphics card; a dedicated GPU is recommended for 600k particles at high frame rates
- One of the music programs above, playing music. You can also drop any picture onto the window.

### Install

*The source is ahead of the 0.1.0 download: that one only follows Apple Music and has no cover lookup, wallpaper or easter egg yet. Build from source to get them.*

1. Download `AtomPlayer-0.1.0-win-x64.zip` from [Releases](../../releases) and unzip it anywhere.
2. If Windows says a DLL is missing, run `vc_redist.x64.exe` from the folder once.
3. Start `AtomPlayer.exe`, then play something in Apple Music.

Windows SmartScreen may warn that the app is from an unknown publisher (it is not code-signed). Choose *More info → Run anyway*.

### Keys

| Key | Action |
|---|---|
| `1`–`9`, `Q`–`P`, `A`–`L`, `Z`–`/` | Show one scene (36 in all, along the keyboard) |
| `0` | Back to automatic |
| `Space` | A drop, by hand |
| `←` `→` | Previous / next scene (with your own pictures: previous / next picture) |
| `Ctrl+Alt+W` / `Ctrl+Alt+N` | Wallpaper on and off / next scene, from anywhere (can be changed in the side panel) |
| `F` / `F11` | Full screen |
| `Tab` | Side panel (or move the mouse and click the round button at the top left) |
| Mouse drag / wheel | Look around / zoom |

Command line: `AtomPlayer.exe [pictures…] [--swap 12] [--scene shell] [--size 1920x1080] [--count 600000] [--offline]`

### Privacy

- Sound is taken only from the music programs listed above, one at a time, analysed in memory to find the beat and loudness, and thrown away at once. Nothing is recorded, saved or sent.
- The network is used for two things only. Missing covers: the **title and artist** are sent to Apple's store search and Deezer's search, and the result is kept in memory only. Artist logos: the artist's **name** is sent to TheAudioDB, Wikipedia/Wikimedia, MusicBrainz and Fandom wikis, and the artist's official site may be opened to fetch an image. Logos are cached in a `logos` folder next to the app (at most 30 MB). Start with `--offline` to turn this off. Your own images put in `logos` (named after the artist) are used first and never deleted.

### Build from source

1. Visual Studio 2022 with C++, Qt 6.10+ for MSVC 2022 x64 (with Shader Tools), CMake and Ninja (both come with Qt).
2. Unzip [ONNX Runtime 1.32.0 for Windows x64](https://github.com/microsoft/onnxruntime/releases/download/v1.32.0/onnxruntime-win-x64-1.32.0.zip) into `third/onnxruntime/`.
3. Download [`onnx/model.onnx`](https://huggingface.co/onnx-community/depth-anything-v2-small/resolve/main/onnx/model.onnx) from onnx-community/depth-anything-v2-small and save it as `models/depth-anything-v2-small.onnx`.
4. Run `build.bat` (set `QTDIR` if Qt is not in `C:\Qt\6.12.0\msvc2022_64`). The app is built into `build/`; copy the `models` folder next to `AtomPlayer.exe` (and `egg` and `textures` too if you move the program elsewhere).

### Roadmap

- A new release with the features above
- macOS version
- More scenes, and a closer match to the shows they are modelled on

### License

MIT, see [LICENSE](LICENSE). The `egg` folder holds only how strong the song's bass, middle and treble are over time, for keeping time; no music. Third-party components are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Atom Player is not affiliated with Apple or with any artist; artist names and logos belong to their owners.

---

## 中文

Atom Player 是一个 Windows 小程序，适合放在副屏、电视或者桌子后面的墙上。你在 **Apple Music、Spotify、网易云、QQ 音乐等音乐程序** 里听歌时，它拿到专辑封面，用神经网络估出封面的深度，重建成立体的粒子云，再放进 36 个场景里。这些场景参考了大型演唱会现场的实时视觉：光的隧道、炸开的粒子球、发光玻璃球连成的网、星系、穹顶、极光等等。所有画面都在显卡上实时渲染，跟着节拍动。

### 主要功能

- **封面变立体**：在你的电脑上本地估算封面深度（Depth Anything V2 Small + ONNX Runtime）。封面里有明确的主体（人物、生物、物件）时，粒子会像碰到实物一样绕着它流动；只有认出主体时，才会用依赖主体的场景。
- **跟着音乐**：只听音乐程序的声音（不碰麦克风，也不听整台电脑），识别节拍、底鼓、军鼓、蓄力和高潮，在重拍上切换场景。什么都不录、不存。
- **36 个场景**：按曲风自动挑选（硬核电子、舞曲、慢歌、乐队），也可以随机或按顺序；每个场景都能在侧边栏单独开关。
- **文字和 logo**：会读出封面上的标题，没有主体时可以拿它当主体。可以从免费的公开来源查歌手 logo 并放进画面；查不到就用粒子写出歌手名字。
- **适配各种屏幕**：自动识别 HDR、广色域（P3）和 10 位色深。帧率（60 / 120 / 240 / 跟随屏幕）、粒子数量、清晰度都能在侧边栏调；没有音乐时自动降到 60 帧省电。
- **适配常见的音乐程序**：Apple Music、AM Player、iTunes、Spotify、网易云音乐、QQ 音乐、酷狗、酷我、TIDAL、Amazon Music、Deezer、YouTube Music（桌面版）、Windows 媒体播放器、foobar2000、MusicBee、AIMP、Winamp。只听正在放歌的那一个，不听浏览器。目前只有 Apple Music 用真歌测过，其他的是用模拟程序测的。
- **没有封面时去查**：按歌名和歌手查苹果商店和 Deezer 的公开搜索；查不到就用歌名做画面。
- **暂时当壁纸**：按 `Ctrl+Alt+W` 放到桌面图标后面，再按一次回来，不会改你原来的壁纸。
- **彩蛋**：放 ILLENIUM 原版的 “I'll Come Runnin'”，会出现参考现场演出做的太空画面，全部由着色器实时算出来，并和歌对拍。
- **镜头**：轻轻晃动，基本保持在主体正面。鼠标拖动可以转视角（松手后会自己回正），滚轮缩放。

### 系统要求

- Windows 10 或 11，64 位
- 支持 DirectX 11 的显卡；想用 60 万粒子跑高帧率，建议独立显卡
- 上面任意一个音乐程序正在放歌。也可以直接把任意图片拖进窗口。

### 安装

*源码比 0.1.0 安装包新：安装包只跟随 Apple Music，还没有查封面、壁纸和彩蛋，想用要先从源码编译。*

1. 在 [Releases](../../releases) 下载 `AtomPlayer-0.1.0-win-x64.zip`，解压到任意位置。
2. 如果提示缺少 DLL，运行一次文件夹里的 `vc_redist.x64.exe`。
3. 打开 `AtomPlayer.exe`，然后在 Apple Music 里放歌。

程序没有代码签名，Windows SmartScreen 可能提示“未知发布者”，点“更多信息 → 仍要运行”即可。

### 按键

| 按键 | 作用 |
|---|---|
| `1`–`9`、`Q`–`P`、`A`–`L`、`Z`–`/` | 切到某个场景（一共 36 个，沿键盘排列） |
| `0` | 回到自动 |
| 空格 | 手动来一次“爆点” |
| `←` `→` | 上一个 / 下一个场景（用自己的图片时是上一张 / 下一张） |
| `Ctrl+Alt+W` / `Ctrl+Alt+N` | 进出壁纸 / 下一个场景，在哪儿都能按（侧边栏里可以改） |
| `F` / `F11` | 全屏 |
| `Tab` | 侧边栏（或者动一下鼠标，点左上角的圆按钮） |
| 鼠标拖动 / 滚轮 | 转视角 / 远近 |

### 隐私

- 声音只取自上面列出的音乐程序，一次只听一个，在内存里算出节拍和响度后马上丢弃，不录音、不保存、不上传。
- 联网只为两件事。一是查缺的封面：把**歌名和歌手**发给苹果商店和 Deezer 的公开搜索，结果只放在内存里。二是查歌手 logo：只把**歌手名字**发给 TheAudioDB、维基百科/维基共享资源、MusicBrainz 和 Fandom 维基，还可能打开歌手官网取图。logo 缓存在程序旁边的 `logos` 文件夹（最多 30 MB）。用 `--offline` 启动可以完全不联网。你自己放进 `logos` 的图片（用歌手名命名）优先使用，而且永远不会被删除。

### 从源码编译

见上方英文部分的 *Build from source*。

### 以后的计划

- 带上述新功能的新安装包
- macOS 版
- 更多场景，以及和参考的现场画面更接近

### 许可证

MIT，见 [LICENSE](LICENSE)。`egg` 文件夹里只有歌曲低、中、高音随时间的强弱，用来对拍，不含音乐。第三方组件见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。Atom Player 与 Apple 及任何歌手都没有关系，歌手名字和 logo 归各自所有者。
