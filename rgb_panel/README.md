# ATK-DNESP32S3 触屏音乐播放器

适配正点原子 ATK-DNESP32S3、J1 的 40 针 480×272 RGB 屏、GT9xx 触摸、J2 的 TF 卡槽和 ES8388 板载喇叭。使用 ESP-IDF 6.1.1 编译，界面采用 LVGL 8.3.11，MP3 解码使用 espressif/esp_audio_codec 2.7.0。

![播放界面](docs/playing.png)
![选曲界面](docs/library.png)

图片来自实际 LVGL 界面的桌面渲染。曲名和时间为模拟数据。桌面渲染不包含板上的绿色干扰。

## 启动和操作

1. 准备一张 FAT32 TF 卡，把自己的 MP3 或 PCM WAV 放在根目录或子目录。第一次测试可用 44.1 kHz、16 位、双声道 PCM WAV。先接好 RGB 屏，插卡后再上电。
2. 在 VS Code 中打开本目录，在 ESP-IDF 扩展中选择 ESP-IDF 6.1.1 和本板的实际串口。也可以在已激活环境的 ESP-IDF 终端中执行下面的命令。将 COMx 替换为实际端口。烧录会替换原固件。
3. 首次使用请完整烧录，工程采用 16 MB Flash、八线 PSRAM 和单应用大分区。单独写入应用可能会沿用原来的小分区表。无需全片擦除。
4. 屏幕显示“准备就绪”后，点中间播放键开始播放。上电默认音量 35%，不会自动出声。串口监视速率 115200，按 Ctrl+] 退出监视。

```powershell
idf.py build
idf.py -p COMx flash monitor
```

| 触摸位置 | 功能 |
| --- | --- |
| 顶部“试音” | 绕过文件和解码器，播放 0.72 秒、750 Hz 的低电平测试音。试音使用固定幅度，独立于音量条，无卡也能测试，结束后恢复原播放状态 |
| 中间大按钮 | 播放、暂停、继续。暂停时关闭功放 |
| 左右按钮 | 上一首、下一首。播放结束按列表循环 |
| 右上列表 | 每页 4 首，上下翻页，点歌名立即播放，左上返回 |
| 歌名下方 | 播放或暂停时拖动定位，松手生效。拖到最右端切到下一曲 |
| 底部音量条 | 松手设置 0 到 100%，左右声道取平均后送往单声道功放 |
| 右上刷新 | 停止播放、重新挂载并扫描，保留音量。缺卡时可插卡后重试 |

- 扫描根目录及最多 4 层子目录，最多取 512 首，按路径排序。支持长文件名、UTF-8 和常用汉字。标题取文件名，忽略扩展名和 ID3 封面。路径含挂载点和结束符上限 1024 字节，标题缓存 256 字节。超长标题按 UTF-8 字符边界截取。
- 支持普通 MP3 和 RIFF WAVE 格式的 16 位小端整数 PCM，单声道或双声道，8 至 48 kHz。单文件小于 2 GiB。WAV 按采样帧定位。MP3 跳过 ID3 标签，优先读取 Xing、Info、VBRI 帧数，否则按实际音频字节数和帧头码率估算秒数。解码器返回的 320 代表 320 kb/s，计算时会换算为 320000 bit/s。MP3 拖动按字节偏移重新找帧，变码率文件可能有偏差。FLAC、AAC、浮点和 24 位 WAV 暂不支持。
- 播放器以只读方式打开音频，挂载失败不会格式化卡。请避免播放中拔卡。遇到坏文件可手动切歌，换卡建议关机操作。

## 硬件及共用引脚

以随附的 ATK_DNESP32S3_V1.1.pdf 第 1 到 3 页和已能点亮的原 RGB 工程为准。另附 34 针 8080 接口 LCD 原理图及 NT35510 文档对应其他显示接口。本工程沿用 RGB DE 模式，8 MHz 像素时钟，不发送 8080 初始化指令。

| 功能 | 连接 |
| --- | --- |
| RGB 时序 | DE 接 GPIO4，PCLK 接 GPIO5，HSYNC 和 VSYNC 不接 |
| RGB 数据，低位到高位 | B3…B7 接 17、16、15、7、6。G6、G7 接 8、18。R3…R7 接 45、48、47、21、14 |
| 板级 I²C0 | SDA 41，SCL 42。XL9555 地址 0x20，ES8388 地址 0x10，均为 7 位地址 |
| XL9555 | P1.0 背光高有效，P1.1 触摸复位低有效，P0.2 功放关断高有效 |
| GT9xx I²C1 | SDA 39，SCL 38，INT 40。按复位时序选址，探测 0x5D、0x14。本机屏幕实测返回 GT9147、0x5D、480×272 |
| TF 卡 SPI2 | MOSI 11，SCLK 12，MISO 13，CS 2 |
| ES8388 I²S0 | MCLK 3，BCLK 46，LRCK 9，DSDIN 10。Philips I²S，每声道 16 位有效数据、32 位时隙，BCLK 为采样率的 64 倍，MCLK 为采样率的 256 倍 |

**共线限制**　板载音频与 LCD G2…G5 共用 GPIO10、9、46、3。按无需改线、使用板载喇叭的选择，四路由 I²S 独占，RGB 驱动中对应项为 -1。显示只保留绿色的两位高位可控，播放时可能有绿色纹理或闪动，停止时绿色精度也会受限。桌面预览使用完整 RGB565。

另一路 GPIO14 同时连到 ES8388 的 ASDOUT 和屏幕 R7。启动时将寄存器 0x0B 的 TRI 位置 1，读回确认后才允许 LCD 输出 R7。音频初始化失败时保留屏幕错误提示并释放 GPIO14。功放由 ES8388 的 LOUT2、ROUT2 经板上 MD8002A 驱动，P0.2 拉低时出声。保留实测可用的双路输出配置，耳机口 OUT1 也有信号，模拟增益低于板载喇叭，左右声道均为混合后的单声道。未启用录音。

## 模块和移植入口

| 文件 | 职责 |
| --- | --- |
| [board.h](main/board/board.h)、[board.c](main/board/board.c) | 引脚、板级 I²C 和 XL9555 读改写 |
| [display.c](main/drivers/display.c) | 屏幕时序、PSRAM 帧缓冲、8 行内部 DMA 缓冲和区域刷新 |
| [touch.c](main/drivers/touch.c) | GT911 复位、地址探测、单点读数与坐标映射 |
| [sd_card.c](main/drivers/sd_card.c) | SPI 总线和 FAT 挂载、重新挂载 |
| [audio_out.c](main/drivers/audio_out.c) | ES8388、I²S、采样率切换、音量和功放 |
| [library.c](main/player/library.c)、[media.c](main/player/media.c)、[stream.c](main/player/stream.c) | 扫描、格式与边界检查、流式解码和定位 |
| [player.c](main/player/player.c) | 播放任务、命令队列、曲目切换和状态快照 |
| [player_ui.c](main/ui/player_ui.c)、[han16.c](main/ui/han16.c) | LVGL 控件、中文字体和触摸事件 |
| [app_main.c](main/app_main.c) | 初始化顺序、LVGL 显示和输入回调、界面主循环 |

主任务独占 LVGL。界面通过 [player.h](main/player/player.h) 发送命令、读取快照和复制标题。CPU1 播放任务独占文件和解码器，持锁时仅发布快照或复制标题，读卡和写 I²S 在锁外进行。移植到不同分辨率时还要调整界面布局和缓冲区行数。工程根目录的 CMake 兼容处理用于解决音频组件 2.7.0 在含空格路径下的链接问题，无需改动 managed_components。

## 诊断与验证

### 音频输出自检

ES8388 复位后等待 100 ms，分阶段开启模拟电源和参考电压，寄存器 0x00 使用 0x06，保留 EnRef。再等待 100 ms，开启 DAC 和两组输出，检查 0x0B 的 TRI 位，保留 LCD 使用 GPIO14。每次开始输出或更换采样率，先启动 I²S，让寄存器 0x02 依次写入 0xF0 和 0x00 以重新同步芯片状态机。等待时钟稳定，再解除静音，最后打开功放。

| 串口标志 | 表示什么 |
| --- | --- |
| `ES8388 verified` | 已读回参考电压使能、DAC 电源、混音、输出音量及共享引脚设置 |
| `I2S edges/s` | RGB 初始化后在功放关闭、DAC 静音时用 PCNT 计数上升沿。44.1 kHz 自检时 MCLK 约 11.29 MHz、BCLK 约 2.82 MHz、LRCK 约 44.1 kHz。采样窗口为 1.5 ms，结果有计时误差。DOUT 应有变化 |
| `XL9555 P0.2=0, speaker on` | 已读回功放关断脚为低。暂停或停止后应变为 1 |
| `PCM peak=.../32768` 和 `TX OK` | 此窗口的音量处理后峰值及 I²S 写入结果。试音峰值约为 3200，音乐开头有静音时可先等几秒再观察 |

这些标志能定位数字链路问题，实际声压需要听音确认。若试音有声而文件无声，优先核对音量、文件和解码日志。若两者都无声，先检查上面四项，再检查板上功放供电和喇叭连接。

### 其余检查

- 串口查找 `GT9`、`UI ready 480x272, touch=1 audio=1`、`Mounted /sdcard on SPI2` 和 `tracks`。扫描和界面初始化异步执行，日志顺序可能变化。选择歌曲后应出现 `Open` 和 `I2S ... Hz`。
- 若按键与触点方向相反，运行 `idf.py menuconfig` 打开 **SD music player**，按实际情况切换 XY 互换、水平镜像或垂直镜像。默认从 GT911 读出坐标范围并自动识别竖向坐标系。
- 若提示未挂载，确认使用 J2、卡为 FAT32，检查其他模块对 SPI 引脚的占用，点刷新。若没有歌曲，检查扩展名和目录层数。若显示音频异常，请检查串口中的 XL9555、ES8388 和 I²S 错误。
- 桌面回归测试需要 Python 3 和 GCC，先通过 `idf.py reconfigure` 安装组件，再在工程根目录运行 `python tests/check_host.py`。它测试 WAV 块、ID3 边界、MP3 帧定位，使用 LVGL 软件渲染及模拟点击检查控件，生成图片到 `build/host`。它不运行芯片专用解码库或硬件驱动。
- [实板启动测试](pytest_rgb_panel_lvgl.py) 供装有 pytest-embedded 的 ESP-IDF 测试环境使用。上板后还应验证真实触摸、读卡、MP3 和 WAV 的声音、暂停、切歌、拖动以及长时间播放稳定性。

## 参考和许可

[正点原子音乐播放例程](https://github.com/openedv/ATK-DNESP32S3-Board/tree/master/2_examples/1_ESP_IDF/1_basic_routines/30_music)　[ES8388 数据手册，寄存器 4、11](https://cdck-file-uploads-global.s3.dualstack.us-west-2.amazonaws.com/nvidia/original/3X/8/e/8e96745bc8832c87705aa1826ac403156db448f1.pdf#page=18)

汉字位图来自 [GNU Unifont 16.0.04](https://unifoundry.com/pub/unifont/unifont-16.0.04/)，子集 Han16 随附 [SIL OFL 1.1](main/ui/OFL-1.1.txt)。LVGL 和音频组件各自的许可随组件提供。
