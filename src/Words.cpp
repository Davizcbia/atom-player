#include "Words.h"
#include <QHash>
#include <atomic>
#include <windows.h>

namespace {
std::atomic<bool> inEnglish{false};
const QHash<QString, QString>& book()
{
    static const QHash<QString, QString> all = [] {
        static const char* const pairs[][2] = {
            // the scenes
            {"封面成形", "Cover, forming"}, {"封面漂浮", "Cover, drifting"}, {"爆裂", "Shatter"}, {"拱门", "Arches"}, {"沙化", "Sand"}, {"细丝", "Threads"}, {"碗", "Bowl"}, {"垂线", "Strings"}, {"圆环", "Rings"},
            {"穹顶", "Dome"}, {"喷泉", "Fountain"}, {"纸屑", "Confetti"}, {"烟柱", "Smoke plumes"}, {"歌手 logo", "Artist logo"}, {"星流", "Star stream"}, {"光球", "Ball of beams"}, {"云团", "Nebula"}, {"音箱", "Speakers"},
            {"光球尘雾", "Orbs and dust"}, {"旋涡之眼", "Eye of the vortex"}, {"旷野", "Open land"}, {"舞台灯", "Stage lights"}, {"封面屏幕墙", "Wall of screens"}, {"光速", "Light speed"}, {"光环隧道", "Tunnel of halos"}, {"黑洞", "Black hole"},
            {"双星系", "Twin galaxies"}, {"烟花球", "Fireworks"}, {"极光", "Aurora"}, {"光环和羽毛", "Halo and feathers"}, {"光绳", "Ropes of light"}, {"连线光球", "Linked orbs"}, {"电流网", "Electric net"}, {"粒子球", "Particle sphere"},
            {"流线场", "Field lines"}, {"断弧", "Broken arcs"}, {"石门", "Stone gate"}, {"天窗长廊", "Hall of windows"}, {"立像柱廊", "Statue hall"}, {"名字闪电", "Name in lightning"}, {"石柱", "Pillars"}, {"光茧和光门", "Cocoon and gates"}, {"光门", "Gates of light"}, {"陨石谷", "Crater"}, {"丝网星云", "Silk nebula"}, {"灯廊", "Hall of lamps"}, {"星球", "Planets"}, {"霓虹柱廊", "Neon colonnade"}, {"线描教堂", "Church of lines"}, {"火", "Fire"}, {"圆门", "Round door"},
            // the pages
            {"效果", "Scenes"}, {"听歌", "Hearing"}, {"光敏性癫痫警告", "Photosensitive epilepsy warning"},
            {"本程序包含闪烁的灯光和快速变化的画面，可能使少数人癫痫发作，包括以前从未发作过的人。", "This program shows flashing lights and quickly changing pictures. In a small number of people these can cause epileptic seizures, even in people who never had one."},
            {"如果你或家人有癫痫病史，请先咨询医生再使用。", "If you or anyone in your family has a history of epilepsy, ask a doctor before using it."},
            {"如果出现头晕、视线模糊、眼睛或肌肉抽动、意识恍惚，请立即停止观看并就医。", "If you feel dizzy, your sight blurs, your eyes or muscles twitch or you lose awareness, stop watching at once and see a doctor."},
            {"减少闪光", "Fewer flashes"}, {"正常", "Normal"}, {"减少", "Fewer"}, {"闪光", "Flashing"}, {"可以降低风险，但不能保证完全安全", "Lowers the risk, but cannot make it safe for everyone"}, {"现场的感觉，有闪光", "As at a show, with flashes"},
            {"以后可以在侧边栏的“显示”里改", "You can change this later in the side panel, under Display"},
            {"把鼠标移到左边", "Move the mouse to the left edge"}, {"现在是演示，放一首歌就跟着它走", "This is a demo. Play a song and it follows"},
            {"“强”会像现场那样快速频闪，光敏的人不要打开。再点一次“强”确认。", "Strong strobes quickly, as at a show. Do not turn it on if flashing light can harm you. Click Strong again to confirm."},
            {"会像现场那样快速频闪。光敏的人请选“减少”。", "It strobes quickly, as at a show. If flashing light can harm you, choose Fewer."},
            {"所有场景、彩蛋和侧边栏都压住快闪。能降低风险，但不能保证完全安全。", "Quick flashes are held down in every scene, easter egg and the side panel. This lowers the risk but cannot make it safe for everyone."},
            {"光敏的人请选“减少”。", "If flashing light can harm you, choose Fewer."}, {"听到的鼓", "Drums as they are heard"}, {"底鼓", "Kick"}, {"军鼓", "Snare"}, {"踩镲", "Hats"},
            {"鼓点怎么来（按 L 也能切换）", "Where the drums come from (L switches)"}, {"只听", "Only heard"}, {"听＋猜", "Heard and reckoned"},
            {"听到的鼓之外，还会算出拍子：歌里听不清的鼓按拍子补上，换场景对齐小节。", "Besides the drums that are heard the beat is reckoned: drums the mix hides are put in by it, and scenes change with the bars."},
            {"听到鼓才动，听不到就不动，一下都不补。", "It moves when a drum is heard and only then. Nothing is put in."},
            {"记住听过的歌", "Remember songs"}, {"第二次放同一首歌时，会提前知道哪里蓄力、哪里爆发，场景跟着整首歌排。只在这台电脑上记低中高音的强弱数字，不存声音，最多 50 MB。", "The second time a song plays, its builds and drops are known beforehand and the scenes follow the whole song. Only numbers are kept, on this computer alone: how strong the lows, mids and highs are. No sound, 50 MB at most."},
            {"已记 %1 首，%2 MB", "%1 songs, %2 MB"}, {"清空", "Forget all"}, {"再点一次，全部清空", "Click again to forget all"},
            {"这首歌记得，按整首编排", "This song is known: arranged as a whole"}, {"第一次听这首，正在记（%1%）", "New song, learning it (%1%)"}, {"性能", "Quality"}, {"显示", "Display"}, {"壁纸", "Desktop"}, {"更新", "Updates"},
            // scenes
            {"自动切换时", "When changing by itself"}, {"跟着曲风", "By genre"}, {"随机", "Random"}, {"按顺序", "In order"}, {"已开 %1 / %2", "%1 of %2 on"}, {"全选", "All"}, {"全取消", "None"},
            {"停在「%1」", "Staying on “%1”"}, {"恢复自动", "Resume"},
            {"闪光（强：像现场那样频闪）", "Flashing (strong: strobes as in the shows)"}, {"强", "Strong"}, {"停在这里", "Staying here"}, {"正在放", "On now"}, {"点一下就放", "Click to show"}, {"会自动出现", "Comes by itself"}, {"不自动出现", "Left out"},
            {"封面和名字", "Cover and name"}, {"走廊和门", "Halls and gates"}, {"宇宙和天空", "Space and sky"}, {"光和粒子", "Light and particles"}, {"只显示封面", "Only the cover"},
            // quality
            {"%1 万", "%1"}, {"一键设置", "Presets"}, {"省电", "Saving"}, {"均衡", "Balanced"}, {"最好", "Best"}, {"方式", "What comes first"}, {"画面优先", "Picture"}, {"流畅优先", "Smoothness"},
            {"帧率固定，粒子随显卡的余力自动增减。", "The frame rate is fixed; the number of particles follows what your graphics card can spare."},
            {"粒子数量固定，帧率看显卡有多快。", "The number of particles is fixed; the frame rate depends on your graphics card."},
            {"这是你以前的设置，照旧保留。想让程序自己调，选“流畅优先”。", "These are your earlier settings, kept as they were. Choose “Smoothness” to let the program adjust itself."},
            {"每秒几帧", "Frames per second"}, {"跟随屏幕", "As screen"}, {"粒子最多加到", "Particles, at most"}, {"粒子数量", "Particles"}, {"帧率上限", "Frame rate limit"}, {"清晰度", "Sharpness"},
            {"抗锯齿（屏幕墙和凤凰用得到）", "Anti-aliasing (wall of screens, phoenix)"}, {"自动", "Auto"}, {"关", "Off"}, {"开", "On"}, {"%1 倍", "%1×"}, {"用电池时自动省电", "Save power on battery"},
            {"现在每秒 %1 帧，%2粒子", "Now %1 frames per second, %2 particles"},
            {"正在用电池，暂时换成省电的设置。插上电源后恢复；现在也可以改，只在用电池时算数。", "On battery: power-saving settings for now, yours come back when plugged in. Changes made now count only on battery."},
            {"正在用电池，按你刚才改的来。插上电源后恢复原来的设置。", "On battery, with the settings you just chose. The earlier ones come back when plugged in."},
            {"显卡跟不上这么多粒子，没到设定的帧率。想更流畅，把粒子调少，或者选“流畅优先”。", "The graphics card cannot keep up with this many particles. For smoother motion use fewer, or choose “Smoothness”."},
            {"清晰度降到 %1%", "sharpness lowered to %1%"}, {"抗锯齿降到 %1 倍", "anti-aliasing lowered to %1×"}, {"抗锯齿关掉了", "anti-aliasing turned off"}, {"为了保住帧率，", "To keep the frame rate: "}, {"，", ", "}, {"。", "."},
            {"帧率越高越耗电。没有音乐时最多 60 帧。", "Higher frame rates use more power. Without music it stays at 60 or less."},
            // display
            {"关闭", "Off"}, {"高光亮度（只在 HDR 里有用）", "Highlights (HDR only)"}, {"柔和", "Soft"}, {"标准", "Standard"}, {"最亮", "Brightest"}, {"广色域", "Wide colour"}, {"启动动画（风吹散沙子）", "Opening (wind over sand)"},
            {"这块屏幕", "This screen"}, {"：", ": "}, {"HDR 已开", "HDR is on"}, {"系统管理颜色", "colours managed by Windows"}, {"普通模式", "standard mode"}, {"，%1 位", ", %1-bit"}, {"，最亮 %1 尼特，白色 %2 尼特", ", peak %1 nits, white %2 nits"},
            {"，P3 覆盖 %1%", ", %1% of P3"}, {"正在输出：", "Output: "}, {"普通亮度", "standard brightness"}, {"，16 位浮点", ", 16-bit float"}, {"，10 位", ", 10-bit"}, {"，8 位", ", 8-bit"}, {"，广色域", ", wide colour"},
            {"Windows 的“SDR 内容亮度”调得很高，已经接近或超过屏幕报的最高亮度，留给高光的空间很小。把它调低一些，HDR 会更明显。", "Windows’ “SDR content brightness” is close to or above the screen’s peak, so little is left for highlights. Lower it and HDR will show more."},
            {"这块屏幕支持 HDR，但 Windows 里没有打开。在 Windows 设置的“显示”里打开后，这里会自动跟上。", "This screen can do HDR, but it is off in Windows. Turn it on under Settings > Display and it is used here by itself."},
            {"普通模式下 Windows 不管理颜色，画面直接按屏幕自己的色域显示，“广色域”开关不起作用。", "In standard mode Windows does not manage colours: the picture uses the screen’s own range and “Wide colour” has no effect."},
            // desktop
            {"设为壁纸", "Put on the desktop"},
            {"画面会铺满一个屏幕，放在桌面图标后面。你的壁纸不会被改，退出后桌面照旧。按快捷键或点任务栏右下角的图标回到窗口。", "The show fills one screen, behind the desktop icons. Your wallpaper is not changed. To come back, press the shortcut or click the icon at the right end of the taskbar."},
            {"下一个效果的快捷键（在哪儿都能按）", "Shortcut for the next scene (anywhere)"}, {"壁纸的快捷键（在哪儿都能按，开或关）", "Shortcut for desktop on / off (anywhere)"}, {"按下新的组合…", "Press the new keys…"}, {"没有", "None"},
            {"取消", "Cancel"}, {"更改", "Change"}, {"不用", "Clear"}, {"要带 Ctrl、Alt 或 Win。Esc 取消。", "With Ctrl, Alt or Win. Esc cancels."}, {"要带 Ctrl、Alt 或 Win。", "It needs Ctrl, Alt or Win."}, {"%1 被别的程序占用了，换一个吧。", "%1 is used by another program. Try a different one."},
            {"放在哪个屏幕", "Which screen"}, {"窗口所在的", "The window’s"}, {"主屏幕", "Main screen"}, {"被全屏或最大化的窗口挡住时", "When covered by a full-screen window"}, {"暂停省电", "Pause"}, {"照常", "Keep going"},
            {"打开 Atom Player 时直接设为壁纸", "Start on the desktop"}, {"否", "No"}, {"是", "Yes"}, {"退出壁纸，回到窗口", "Back to the window"}, {"关闭 Atom Player", "Quit Atom Player"},
            {"Atom Player 壁纸：点这里回到窗口", "Atom Player on the desktop: click to come back"}, {"Atom Player 壁纸：点这里或按 %1 回到窗口", "Atom Player on the desktop: click or press %1 to come back"},
            // updates
            {"现在是 %1 版%2", "This is version %1%2"}, {"，自己编译的", ", built from source"}, {"已经从 %1 更新到这一版。", "Updated from %1."}, {"有新版本 %1%2", "Version %1 is out%2"}, {"（%1）", " (%1)"}, {"正在下载，%1%", "Downloading, %1%"},
            {"这个程序是自己编译的，更新不会动它。想要新版，到下载页拿。", "This copy was built from source, so updates leave it alone. Get the new version from the download page."},
            {"这次要重新下载整个程序，到下载页拿。", "This time the whole program has to be downloaded again, from the download page."}, {"打开下载页", "Download page"}, {"安装并重新打开", "Install and restart"}, {"下载（%1 MB）", "Download (%1 MB)"}, {"下载", "Download"},
            {"不再跳过这一版", "Do not skip this version"}, {"跳过这一版", "Skip this version"}, {"已经下载好，关掉程序时会自动装上。", "Downloaded. It is installed when you close the program."}, {"已经装好，重新打开就是新版本。", "Installed. Start the program again to use it."},
            {"正在检查…", "Checking…"}, {"立即检查", "Check now"}, {"已经是最新版本。", "You have the newest version."}, {"有新版本时", "When there is a new version"}, {"不检查", "Off"}, {"只提醒", "Tell me"}, {"先下载好", "Download"}, {"退出时装", "Install"},
            {"不联网，也不提醒。上面的“立即检查”还能用。", "Nothing is asked and nothing is shown. “Check now” above still works."}, {"每天最多看一次有没有新版本。有的话，左上角的按钮上会有一个绿点。", "Looks at most once a day. If there is one, the button at the top left gets a green dot."},
            {"有新版本就在后台下载，装不装由你点。", "Downloads new versions in the background; you decide when to install."}, {"在后台下载，你关掉程序时装上。Windows 关机时不装。", "Downloads in the background and installs when you close the program, but not while Windows shuts down."},
            {"不喜欢这一版？", "Not happy with this version?"}, {"回到 %1 版", "Back to version %1"}, {"会重新打开程序，并且不再提醒现在这一版。你的设置和 logo 不变。", "The program restarts and no longer offers the present version. Your settings and logos stay."},
            {"连不上更新服务器，过会儿再试。", "The update server cannot be reached. Try again later."}, {"更新信息读不懂，没有采用。", "The update information could not be read and was not used."}, {"下载的文件不对，已经删掉。", "The downloaded file was not right and has been deleted."},
            {"写不进程序所在的文件夹，请到下载页手动更新。", "The program’s folder cannot be written to. Please update by hand from the download page."}, {"没有下载完，过会儿再试。", "The download did not finish. Try again later."}, {"更新包读不懂。", "The update package could not be read."},
            {"更新包里有不该有的文件，没有采用。", "The update package holds files that do not belong there; it was not used."}, {"更新包坏了。", "The update package is damaged."}, {"磁盘写不下更新。", "There is no room on the disk for the update."}, {"更新包里没有程序。", "The update package has no program in it."},
            {"上一次更新没有装完，也还没能恢复。关掉程序再开一次。", "The last update was not finished and could not be undone yet. Close the program and start it again."}, {"没有准备好的更新。", "No update is ready."}, {"还有另一个 Atom Player 开着，关掉它再装。", "Another Atom Player is running. Close it, then install."},
            {"旧版本的备份删不掉，没有装。", "The backup of the old version could not be removed; nothing was installed."}, {"有文件换不了，已经恢复原样。", "Some files could not be replaced; everything was put back."},
            {"有文件换不了，也没能全部恢复。关掉程序再开一次；打不开的话，运行 update\\previous\\restore.cmd。", "Some files could not be replaced or put back. Close the program and start it again; if it does not start, run update\\previous\\restore.cmd."},
            {"有文件换不了，也没能全部恢复。关掉程序再开一次；打不开的话，运行 update\\newer\\restore.cmd。", "Some files could not be replaced or put back. Close the program and start it again; if it does not start, run update\\newer\\restore.cmd."},
            {"没有上一个版本。", "There is no earlier version."}, {"还有另一个 Atom Player 开着，先关掉它。", "Another Atom Player is running. Close it first."}, {"写不进程序所在的文件夹。", "The program’s folder cannot be written to."},
        };
        QHash<QString, QString> out;
        for (const auto& p : pairs) out.insert(QString::fromUtf8(p[0]), QString::fromUtf8(p[1]));
        return out;
    }();
    return all;
}
}

bool Words::english() { return inEnglish; }
void Words::useEnglish(bool on) { inEnglish = on; }
bool Words::systemIsChinese() { return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE; }
QString Words::of(const QString& chinese) { return inEnglish ? book().value(chinese, chinese) : chinese; }
QString Words::of(const char* chinese) { return of(QString::fromUtf8(chinese)); }
