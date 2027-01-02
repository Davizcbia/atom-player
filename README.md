<p align="center"><img src="docs/images/shell.webp" width="760" alt="Atom Player"></p>

<h1 align="center">Atom Player</h1>

<p align="center">
  Turns the cover of the song you are playing into a 3D particle show that moves with the music.<br>
  把正在播放的歌曲封面变成立体的粒子画面，跟着音乐律动。
</p>

<p align="center">
  <a href="#english">English</a> · <a href="#中文">中文</a> · <a href="../../releases/latest">Download / 下载</a>
</p>

---

## English

Atom Player is a small Windows app for the second screen, the TV or the wall behind your desk. While you listen to **Apple Music, Spotify or another music program**, it takes the album cover, estimates its depth with a neural network, rebuilds it as a 3D particle cloud and stages it in 35 scenes inspired by the visuals of large concert shows. Everything is rendered live on your graphics card and follows the beat.

| | |
|---|---|
| ![The cover, rebuilt from particles](docs/images/form.webp) | ![Linked glass orbs](docs/images/nodes.webp) |
| ![Twin galaxies](docs/images/galaxy.webp) | ![Field lines](docs/images/field.webp) |

*The covers in these pictures were drawn for this page (see `demo/`).*

### New in the source, not in the download yet

The download is still 0.2.1. If you build the app yourself, you also get:

| | |
|---|---|
| ![A sunken land under a shaft of light](docs/images/crater.webp) | ![The hall with windows overhead](docs/images/vault.webp) |
| ![Planets round the name](docs/images/planets.webp) | ![The round door](docs/images/portal.webp) |
| ![Opening the side panel](docs/images/panel-open.webp) | ![Choosing a scene](docs/images/panel-choose.webp) |

- **15 new places in 13 scenes,** modelled on what the screen of the Sphere showed at live shows: gates and halls, pillars, a sunken land, planets, a wall of fire. The artist's logo or name, or the person on the cover, stands in them. When several artists made the song, they take turns. The name that turns into lightning stands in a storm over wet ground, and meteors shed burning trails over the sunken land.
- **41 scenes in the list.** Six older ones that looked much like another were merged into it, and the aurora now belongs to the first easter egg alone.
- **A new side panel.** No box any more: all 41 scenes are beams of light that come in from the left edge, in the colours of the cover. Point at one and it throws its scene into the air, moving to the beat of your song; click and that picture fills the window. Opening the panel draws the left of the picture into the beams. The names stand still, so you can read them.
- **No keys for single scenes.** Use the side panel: the mouse, the wheel, or `↑` `↓` and `Enter`; a right click leaves a scene out.
- **Hears the drums themselves.** Two small neural networks on your PC pick out kick, snare and hi-hat, about 30 ms after they sound. By default the picture moves only to what was really heard; `L` switches to a second way that also works out the beat and fills in drums it could not hear. The "Hearing" page shows three lamps, so you can see what is found. Very soft drums in slow songs are still missed.
- **Remembers songs.** The second time you play a song it knows where the builds, drops and quiet parts are: the same drop gets the same scene, and the last one gets a big one you have not seen yet. Only how loud the bass, middle and treble were is kept, on your PC (see *Privacy*).
- **Scenes change more softly.** A new place opens out of the middle of the picture instead of being there from one frame to the next.
- **The scene no longer changes** in the middle of a drop, and the program that is really playing is found faster.
- **Covers.** A subject is recognised more often; a cover without one is shown whole.
- **The colours of the new places** come from the cover now. Their grains are finer: every drum throws them outwards, and they come back before the next.
- **Flashing lights.** The first start shows a warning about photosensitive epilepsy and lets you choose *Fewer flashes* or *Normal*; "Display" in the side panel changes it later. *Fewer* slows down every sudden brightening, in all scenes and easter eggs. *Strong* strobes as the shows did: do not use it if flashing light can harm you or someone watching. **No setting makes the app safe for people with photosensitive epilepsy.**
- **The phoenix** flies past nebulas that are real volumetric clouds now: solid bodies with depth, flown past from far to near, with rolling heads, shadows in the folds and light shining through their edges.
- **"Go Back"**: every burst lies a little differently, and its lines are drawn by single grains.
- **Lighter.** In our test it used about a quarter less memory and half the video memory, with the same picture.
- **Closing** the app no longer crashes or hangs now and then.

### Three easter eggs

Three songs have a show of their own. There is nothing to switch on: **play the song in your music program while Atom Player is open.** The picture keeps to the song, also when you pause or skip.

**1. "I'll Come Runnin'"** by ILLENIUM, Zeds Dead & MAKO (the original, 3:42). An eclipse, the earth, a tunnel of light, and an aurora for the second drop.

| | |
|---|---|
| ![First drop](docs/images/egg1a.webp) | ![Second drop](docs/images/egg1b.webp) |

**2. The phoenix.** "Good Things Fall Apart vs. Sad Songs" by ILLENIUM, from *ASCEND (Tour Edits)* (6:06), or "Good Things Fall Apart (Live Edit)" (5:05). Two angels, then a phoenix that flies past nebulas, and past ILLENIUM's covers from 2014 to 2026.

| | |
|---|---|
| ![The phoenix takes off](docs/images/egg2a.webp) | ![Past the tree nebula](docs/images/egg2b.webp) |

**3. "Go Back"** by John Summit, Sub Focus & Julia Church (the original, 3:41). A chequered cloth that is wound up into a funnel, with light bursting out of it.

| | |
|---|---|
| ![The cloth is wound up](docs/images/egg3a.webp) | ![Light bursts out](docs/images/egg3b.webp) |

Remixes and other versions do not start them. All three are drawn by code in real time, modelled on live shows at the Sphere; no video is played.

### Features

- **Cover to 3D.** Depth is estimated on your PC (Depth Anything V2 Small with ONNX Runtime). If the cover has a clear subject, the particles flow around it as if it were solid.
- **Follows the music.** It finds the beat, the kick, the snare, the builds and the drops, and changes scenes on the downbeat.
- **35 scenes,** chosen to suit the genre, at random or in order. Each can be turned on or off.
- **English and Chinese.** Switch at the top of the side panel. The first start follows the language of Windows.
- **Picture or smoothness first.** Fix the number of particles (up to 4 million), or fix the frame rate and let the particles follow what your graphics card can spare. On battery it saves power by itself.
- **HDR, wide colour (P3) and 10-bit** output, detected automatically.
- **Lettering and logos.** The title on the cover is read, and the artist's logo is looked up on free public sources; without one, the name is written in particles.
- **Missing covers** are looked up by title and artist.
- **On the desktop.** `Ctrl+Alt+W` puts the show behind your desktop icons and takes it back. Your wallpaper is not changed.
- **Updates.** It tells you when there is a new version. It can also download and install it, or never ask at all.

**Music programs:** Apple Music, AM Player, iTunes, Spotify, NetEase Cloud Music, QQ Music, KuGou, Kuwo, TIDAL, Amazon Music, Deezer, YouTube Music (desktop app), Windows Media Player, foobar2000, MusicBee, AIMP, Winamp. Browsers are left out on purpose. Apple Music and AM Player were tested with real songs, the others with stand-ins.

<p align="center"><img src="docs/images/sand.webp" width="49%" alt="The opening"> <img src="docs/images/panel-en.jpg" width="49%" alt="The side panel"></p>

### Install

Windows 10 or 11 (64-bit) and a DirectX 11 graphics card; a dedicated one is recommended.

1. Download `AtomPlayer-0.2.1-win-x64.zip` from [Releases](../../releases/latest) and unzip it anywhere.
2. Start `AtomPlayer.exe` and play something. You can also drop any picture onto the window.
3. If Windows says a DLL is missing, run `vc_redist.x64.exe` from the folder once.

The app is not code-signed, so SmartScreen may warn about an unknown publisher: choose *More info → Run anyway*.

Coming from 0.1.0: that version cannot update itself, so unzip the new one by hand. Copy your `settings.ini` and `logos` folder over if you want to keep them.

### Keys

| Key | Action |
|---|---|
| `1`–`9`, `Q`–`P`, `A`–`L`, `Z`–`/` | Show one scene (only in 0.2.1 and before; the letter stands beside it in the side panel) |
| `0` | Back to automatic |
| `L` | How drums are found: only heard, or heard and worked out from the beat (not in the download yet) |
| `Space` | A drop, by hand |
| `←` `→` | Previous / next scene (with your own pictures: previous / next picture) |
| `Ctrl+Alt+W` / `Ctrl+Alt+N` | Desktop on and off / next scene, from anywhere (can be changed) |
| `F` / `F11` | Full screen |
| `Tab` | Side panel (or move the mouse and click the round button at the top left) |
| Mouse drag / wheel | Look around / zoom |

Command line: `AtomPlayer.exe [pictures…] [--swap 12] [--scene shell] [--size 1920x1080] [--count 600000] [--offline]`

### Privacy

- **Sound** is taken only from the music program that is playing, never from the microphone or the whole computer. It is reduced to a few numbers in memory and thrown away; no sound is recorded, saved or sent.
- **Remembered songs** (not in the download yet): for each song, how strong its bass, middle and treble were over time is kept in the `songs` folder beside `settings.ini`, at most 50 MB. These numbers cannot be turned back into music and never leave your PC. Turn it off or clear it on the "Hearing" page.
- **The network** is used for three things:
  - Missing covers: title and artist go to Apple's store search (0.2.1 also asks Deezer's). The result stays in memory.
  - Artist logos: the artist's name goes to TheAudioDB, Wikipedia/Wikimedia, MusicBrainz and Fandom wikis, and the artist's official site may be opened. Logos are kept in the `logos` folder (at most 30 MB); your own images there come first and are never deleted.
  - New versions: at most once a day this page's newest release is looked up. Nothing about you is sent. Turn it off under *Updates*.
- `--offline` turns off the first two.

### Build from source

1. Visual Studio 2022 with C++, Qt 6.10+ for MSVC 2022 x64 (with Shader Tools), CMake and Ninja (both come with Qt).
2. Unzip [ONNX Runtime 1.32.0 for Windows x64](https://github.com/microsoft/onnxruntime/releases/download/v1.32.0/onnxruntime-win-x64-1.32.0.zip) into `third/onnxruntime/`.
3. Download [`onnx/model.onnx`](https://huggingface.co/onnx-community/depth-anything-v2-small/resolve/main/onnx/model.onnx) from onnx-community/depth-anything-v2-small and save it as `models/depth-anything-v2-small.onnx`.
4. Optional, for the second way of finding drums (`L`): turn the `small0` network of [Beat This!](https://github.com/CPJKU/beat_this) into ONNX with `tools/beatexport.py` (needs PyTorch) and save it as `models/beat.onnx`. Without it everything else works.
5. Run `build.bat` (set `QTDIR` if Qt is not in `C:\Qt\6.12.0\msvc2022_64`). The app is built into `build/`.

A program you built yourself is never changed by updates. The covers that the phoenix flies past are only in the download; without them it shows the cover, logos and names of the song you play.

### License

The code is MIT, see [LICENSE](LICENSE). Third-party components are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The `egg` folder holds shapes, movements and how strong each song's bass, middle and treble are over time, for keeping time; no music and no video. The album covers in the download belong to their labels and are **not** covered by the MIT license. Atom Player is not affiliated with Apple, the Sphere or any artist; names, logos and covers belong to their owners.

---

## 中文

Atom Player 是一个 Windows 小程序，适合放在副屏、电视或者桌子后面的墙上。你用 **Apple Music、Spotify、网易云、QQ 音乐等音乐程序** 听歌时，它拿到专辑封面，用神经网络估出深度，重建成立体的粒子云，再放进 35 个场景里。场景参考了大型演唱会的现场视觉，所有画面都在显卡上实时渲染，跟着节拍动。

### 源码里的新内容（下载包里还没有）

下载包还是 0.2.1。自己从源码编译的话，还会有这些（动图见上面英文部分）：

- **15 处新的地方，分在 13 个场景里**，参考了 Sphere 现场大屏上的画面：大门和长廊、石柱、陨石谷、星球、火墙等。里面放的是当前歌手的 logo 或名字，或者封面上的人；合作的歌，几位歌手会轮流出现。会长出闪电的名字站在暴风雨和湿地面之间，陨石谷上空的流星拖着一路燃烧的碎屑。
- **列表里一共 41 个场景**：六个和别的场景很像的老场景合并掉了，极光只留在第一个彩蛋里。
- **全新的侧边栏**：没有面板了，41 个场景是从屏幕左边射进来的 41 道光，颜色跟着封面。指到哪道光，它就把那个场景投到空中，画面踩着你这首歌的拍子动；点一下，画面冲满整个窗口。打开侧边栏时，画面左边会被吸进这些光里。名字站着不动，方便看。
- **去掉了一个场景一个按键**：在侧边栏里选，可以用鼠标、滚轮，或者 `↑` `↓` 加 `Enter`；右键可以让一个场景不再自动出现。
- **直接听鼓**：两个很小的神经网络在你的电脑上认出底鼓、军鼓和踩镲，响了之后大约 30 毫秒就知道。默认只跟着真正听到的鼓动；按 `L` 换成第二种方式，会再推算拍子，把没听清的鼓补上。“听歌”页有三道光，能看到它听到了什么。慢歌里打得很轻的鼓还是会漏。
- **记住听过的歌**：第二次放同一首歌时，它知道哪里是铺垫、哪里是爆点、哪里安静：同一段爆点用同一个场景，最后一段换一个还没出现过的大场景。只在你的电脑上记低音、中音、高音的强弱（见“隐私”）。
- **换场景更柔和**：新场景从画面中间展开，不再一帧之间突然换掉。
- **爆点中途不再换场景**，也能更快找到真正在放歌的那个程序。
- **封面**：更容易认出主体；没有主体的封面会完整显示。
- **新场景的颜色**现在跟着封面走，粒子更细：每个鼓点都会把它们往外推一下，再收回来。
- **闪光**：第一次打开会先显示光敏性癫痫警告，可以选“减少闪光”或“正常”，以后在侧边栏的“显示”页里改。“减少”会放慢所有场景和彩蛋里突然变亮的地方；“强”会像现场那样频闪，如果你或旁边的人对闪光敏感，请不要打开。**不管选哪一档，都不能保证对光敏性癫痫患者安全。**
- **凤凰**飞过的星云改成了真正的体积云：有厚度、有前后，镜头直接从旁边飞过去；云絮会翻卷，褶子里有阴影，边缘透光。
- **“Go Back”**：每次炸开都稍有不同，线条由一颗颗粒子画出来。
- **更省资源**：在我们的测试里，内存少了约四分之一，显存少了一半，画面不变。
- **退出**时不再偶尔崩溃或卡住。

### 三个彩蛋

有三首歌会触发专门的演出。不用开什么开关：**开着 Atom Player，在音乐程序里放这首歌就行。** 画面会一直跟着歌走，暂停、跳播也跟得上。动图见上面英文部分。

1. **“I'll Come Runnin'”**，ILLENIUM、Zeds Dead 和 MAKO（原版，3:42）。日食、地球、光的隧道，第二个 drop 是极光。
2. **凤凰**：ILLENIUM 的 “Good Things Fall Apart vs. Sad Songs”，在 *ASCEND (Tour Edits)* 里（6:06）；或者 “Good Things Fall Apart (Live Edit)”（5:05）。先是两位天使，然后凤凰飞过一座座星云，和 ILLENIUM 从 2014 到 2026 年的封面。
3. **“Go Back”**，John Summit、Sub Focus 和 Julia Church（原版，3:41）。黑白格的布被拧成漏斗，光从里面炸出来。

Remix 和其他版本不会触发。三个都是代码实时画的，参考了 Sphere 的现场演出，不是播放视频。

### 主要功能

- **封面变立体**：在你的电脑上本地估算深度（Depth Anything V2 Small + ONNX Runtime）。封面里有明确的主体时，粒子会像碰到实物一样绕着它流动。
- **跟着音乐**：识别节拍、底鼓、军鼓、蓄力和高潮，在重拍上切换场景。
- **35 个场景**：按曲风自动挑、随机或按顺序，每个都能单独开关。
- **中英文界面**：在侧边栏顶部切换，第一次打开时跟随 Windows 的语言。
- **画面优先或流畅优先**：固定粒子数量（最多 400 万），或者固定帧率、粒子随显卡余力增减。用电池时自动省电。
- **HDR、广色域（P3）、10 位色深**：自动识别。
- **文字和 logo**：会读出封面上的标题，并从免费的公开来源查歌手 logo；查不到就用粒子写出歌手名字。
- **没有封面时**，按歌名和歌手去查。
- **当壁纸**：按 `Ctrl+Alt+W` 放到桌面图标后面，再按一次回来，不会改你原来的壁纸。
- **更新**：有新版本会提醒，也可以设成自动下载安装，或者完全不检查。

**支持的音乐程序**：Apple Music、AM Player、iTunes、Spotify、网易云音乐、QQ 音乐、酷狗、酷我、TIDAL、Amazon Music、Deezer、YouTube Music（桌面版）、Windows 媒体播放器、foobar2000、MusicBee、AIMP、Winamp。特意不听浏览器。Apple Music 和 AM Player 用真歌测过，其他的是用模拟程序测的。

<p align="center"><img src="docs/images/panel-zh.jpg" width="60%" alt="侧边栏"></p>

### 安装

需要 64 位的 Windows 10 或 11，和支持 DirectX 11 的显卡，建议独立显卡。

1. 在 [Releases](../../releases/latest) 下载 `AtomPlayer-0.2.1-win-x64.zip`，解压到任意位置。
2. 打开 `AtomPlayer.exe`，然后放歌。也可以直接把任意图片拖进窗口。
3. 提示缺少 DLL 时，运行一次文件夹里的 `vc_redist.x64.exe`。

程序没有代码签名，SmartScreen 可能提示“未知发布者”，点“更多信息 → 仍要运行”即可。

从 0.1.0 升级：旧版还不会自己更新，请手动解压新版。想保留设置和 logo，把 `settings.ini` 和 `logos` 文件夹复制过来。

### 按键

| 按键 | 作用 |
|---|---|
| `1`–`9`、`Q`–`P`、`A`–`L`、`Z`–`/` | 切到某个场景（只在 0.2.1 和更早的版本里有；侧边栏里每个场景旁边写着对应的键） |
| `0` | 回到自动 |
| `L` | 怎么找鼓：只听，或者听加推算（下载包里还没有） |
| 空格 | 手动来一次“爆点” |
| `←` `→` | 上一个 / 下一个场景（用自己的图片时是上一张 / 下一张） |
| `Ctrl+Alt+W` / `Ctrl+Alt+N` | 进出壁纸 / 下一个场景，在哪儿都能按（可以改） |
| `F` / `F11` | 全屏 |
| `Tab` | 侧边栏（或者动一下鼠标，点左上角的圆按钮） |
| 鼠标拖动 / 滚轮 | 转视角 / 远近 |

### 隐私

- **声音**只取自正在放歌的音乐程序，不碰麦克风，也不听整台电脑。只在内存里算成几个数字，马上丢弃，不录音、不保存声音、不上传。
- **记住的歌**（下载包里还没有）：每首歌只记低音、中音、高音随时间的强弱，放在 `settings.ini` 旁边的 `songs` 文件夹里，最多 50 MB。这些数字还原不成音乐，也不会离开你的电脑。在“听歌”页可以关掉或清空。
- **联网**只为三件事：
  - 查缺的封面：把歌名和歌手发给苹果商店的公开搜索（0.2.1 还会问 Deezer），结果只放在内存里。
  - 查歌手 logo：把歌手名字发给 TheAudioDB、维基百科/维基共享资源、MusicBrainz 和 Fandom 维基，还可能打开歌手官网。logo 存在 `logos` 文件夹（最多 30 MB）；你自己放进去的图片优先使用，永远不会被删除。
  - 看有没有新版本：每天最多查一次本页最新的 release，不发送任何个人信息。可以在“更新”页关掉。
- 用 `--offline` 启动会关掉前两项。

### 从源码编译

步骤见上面英文部分的 *Build from source*。自己编译的程序不会被自动更新改动。凤凰飞过的那些封面只在安装包里；没有时，会显示正在放的这首歌的封面、logo 和名字。

### 许可证

代码是 MIT 许可，见 [LICENSE](LICENSE)。第三方组件见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。`egg` 文件夹里是形状、动作，和歌曲低、中、高音随时间的强弱（用来对拍），不含音乐和视频。安装包里的专辑封面归各唱片公司所有，**不在** MIT 许可范围内。Atom Player 与 Apple、Sphere 及任何歌手都没有关系，名字、logo 和封面归各自所有者。
