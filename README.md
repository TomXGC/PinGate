# PinGate Offline

为 Windows 锁屏加一道离线手机验证。开启手动保护后，按 **Win + L** 锁屏，解锁时输入 **Windows Hello PIN** 和 **Microsoft Authenticator 的 6 位动态码**。需要时打开，最小化后继续运行，退出后恢复普通 PIN。

**[下载 Windows x64 程序包](https://github.com/TomXGC/PinGate/releases/download/v0.11.0/PinGate-Manual-0.11.0-x64.zip)**　·　[查看 v0.11.0 预发布版](https://github.com/TomXGC/PinGate/releases/tag/v0.11.0)　·　[安装与绑定](#安装与绑定)　·　[日常使用](#日常使用)　·　[常见问题](#常见问题)

> [!IMPORTANT]
> 保护范围仅限绑定账户的本机锁屏 PIN。**开机、重启或注销后仍可用普通 PIN 登录**。密码、指纹、人脸、安全密钥和远程桌面等其他方式不受限制。请先确认这个范围符合你的需要。

## 安装前准备

- **电脑**　已在 Windows 11 x64 上测试。先用本人账户的 Windows Hello PIN 在本机登录一次，确保该账户有管理员权限。
- **手机**　安装 Microsoft Authenticator，确保手机和电脑的日期与时间准确。解锁使用离线动态码，无需等待推送。
- **备用登录**　保存工作，先验证至少一种可用的 Windows 系统登录方式。PinGate 是未签名的实验性登录组件，没有紧急恢复码。建议先在可恢复的环境中试用。

## 安装与绑定

### 1. 下载并解压

在 [Releases](https://github.com/TomXGC/PinGate/releases/tag/v0.11.0) 的 **Assets** 里选择 `PinGate-Manual-0.11.0-x64.zip`。右键选择 **全部提取**，解压到准备长期保留的文件夹。普通用户只需要这个包。`PinGate-Source-0.11.0.zip` 和 GitHub 的 `Source code` 供自行编译使用。

<details>
<summary>用 PowerShell 核对程序包的 SHA-256（可选）</summary>

在 ZIP 所在文件夹打开 PowerShell，运行下面的命令。

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\PinGate-Manual-0.11.0-x64.zip
```

v0.11.0 程序包的 SHA-256 应为 `300c88d0ea0aa6bec926fa63230b3a6e5d0415887afc607bc426a326f7119de2`。大小写不影响比对。若不一致，请停止安装并从发布页重新下载。

</details>

### 2. 绑定手机

1. 双击解压后的 **`PinGate.exe`**，点 **进入绑定设置**。确认 Windows 的管理员授权提示后，点 **绑定并试用**。若已经看到这个按钮，直接点它即可。
2. 在手机上打开 **Microsoft Authenticator**，点 **＋ → 其他帐户**，扫描电脑弹窗中的二维码。不同手机的菜单名称可能略有差异，详见 [微软添加帐户说明](https://support.microsoft.com/zh-cn/authenticator/how-to-add-your-accounts-to-microsoft-authenticator)。
3. 找到 **PinGate** 下的 **Windows** 条目，将 6 位动态码填入电脑弹窗，点 **验证并试用**。出现「已添加试用入口」后，关闭设置页。
4. 保留这个版本的 `PinGate.exe`。日后启动保护、管理绑定和卸载都要用它。

**「扫码体验」只生成临时的 Test 条目。** 如果手机上只有 Test，请回到 **绑定并试用** 重新扫码。二维码包含绑定密钥，请勿截图、分享或上传到 GitHub。

<details>
<summary>查看首次打开和管理员授权后的按钮位置</summary>

| 首次打开 | 管理员授权后 |
| --- | --- |
| ![点击右下方的进入绑定设置](docs/images/start.png) | ![点击右下方的绑定并试用](docs/images/bind.png) |

</details>

### 3. 先试一次锁屏解锁

试用期间普通 PIN 和手机图标会同时出现。**看到手机图标时，普通 PIN 仍可能直接解锁。**

1. **先不打开主窗口**，按 **Win + L**，用普通 PIN 解锁，确认这条备用路径可用。
2. **重新双击 `PinGate.exe`**，看到主窗口显示「试用中」后，保持窗口打开或最小化。
3. 等手机换一组码，再按 **Win + L**。打开 **登录选项**，选择带对勾的手机图标，输入原 PIN，按 **Enter** 或点右箭头提交。
4. 手机验证框出现后先点 **取消**，确认电脑仍然锁定。再选同一入口，输入 PIN 和新的手机动态码，点 **验证** 进入桌面。

如果上述任一步失败，先用原 PIN 返回桌面，保留试用状态并查看[常见问题](#常见问题)。

<details>
<summary>查看手机验证框</summary>

![PinGate 手机验证框，包含 6 位动态码输入框、取消和验证按钮](docs/images/phone.png)

</details>

### 4. 启用手动模式

在上一步成功解锁后的 **10 分钟内** 完成设置。保留主窗口，单独打开管理页不会启动保护。

1. 在主窗口点 **管理设置**，同意管理员授权，点 **刷新状态 → 启用手动模式**。
2. 按实际测试结果勾选两项，点 **启用保护**。管理页按钮变成 **恢复试用** 时，手动模式已配置。关闭管理页，保留主窗口。
3. 再按 **Win + L**。确认普通 PIN 入口已隐藏，取消验证仍锁定，输入 PIN 和新手机码能解锁。
4. 回到桌面，在主窗口点 **退出**，再次锁屏。应恢复普通 PIN，手机图标应消失。以后需要保护时，重新打开 `PinGate.exe` 即可。

| 在管理页启用手动模式 | 确认两项测试结果 |
| --- | --- |
| ![管理页右下方的启用手动模式按钮](docs/images/manage.png) | ![勾选普通 PIN 和手机验证测试结果，再点击启用保护](docs/images/confirm.png) |

## 日常使用

| 试用中 | 手动保护运行中 |
| --- | --- |
| ![试用中，原 PIN 仍可直接解锁](docs/images/trial.png) | ![手动保护运行中，仅限本次登录](docs/images/active.png) |
| 普通 PIN 仍可跳过手机验证。 | 主窗口保持运行时，锁屏 PIN 解锁需要手机码。 |

- **开启**　正常登录 Windows 后双击 `PinGate.exe`，确认主窗口显示「手动保护运行中」。程序不会随开机自动启动。
- **继续保护**　点 **最小化**。关闭管理页不影响主窗口。需要锁屏时按 **Win + L**。
- **暂停**　点主窗口的 **退出** 或右上角 **×**，下次锁屏恢复普通 PIN。手机绑定和手动模式设置都保留。
- **恢复试用**　在 **管理设置** 中点 **恢复试用**。之后即使主窗口在运行，普通 PIN 也可直接解锁。

以上图片由程序的对话框模板使用测试数据渲染，不包含真实账户、二维码或验证码。

## 常见问题

| 现象 | 处理方法 |
| --- | --- |
| 看到「请先确认本机 PIN 登录」 | 先用 Windows 自带的 PIN 登录当前账户一次，再打开程序。请在本机操作，避免使用远程桌面。 |
| 已绑定，锁屏却没有手机图标 | 关闭绑定设置页，重新双击 `PinGate.exe` 打开主窗口。确认登录的是绑定账户，再到锁屏的「登录选项」中查看。 |
| 只输入 PIN 也能解锁 | 检查主窗口是否显示「手动保护运行中」。试用状态、退出主窗口或只开管理页都会保留原 PIN。若保护运行中仍能绕过，请视为保护未生效。 |
| 「启用手动模式」是灰色的 | 保持主窗口打开，重新用手机图标完成一次解锁，10 分钟内回管理页点 **刷新状态**。仅在设置页验证绑定码不算解锁。 |
| 验证码无效或已用过 | 确认选了 **PinGate / Windows**，校准两台设备的时间，并等下一组码。绑定时用过的码也不能再次使用。连续输错 5 次会开始冷却，最长 5 分钟。 |
| 输错 PIN 也弹出手机验证框 | Windows 可能在手机验证后才报告 PIN 错误。手机码通过仍需 Windows 接受 PIN。验证框 90 秒后超时。 |

## 手机丢失、换机与卸载

**如果还在锁屏界面**，试用模式下可切回普通 PIN。手动保护运行时，可重启后用原 PIN 登录，暂时不要打开主窗口。重启可能丢失未保存的工作。如果系统登录仍异常，请使用事先验证过的备用登录方式。

**如果已进入桌面**，在主窗口点 **管理设置 → 卸载插件**。也可在 `PinGate.exe` 所在文件夹打开 PowerShell，只打开管理页。

```powershell
.\PinGate.exe --manage
```

若显示 **打开管理页**，点它并完成管理员授权。确认卸载成功并能用普通 PIN 登录后，再从旧手机删除对应条目。换手机时重新执行[安装与绑定](#安装与绑定)，使用新二维码。只删除 EXE 会留下已注册的系统组件。

## 适用范围与安全说明

- 组件仅处理本机绑定账户的锁屏 PIN。能重启电脑并知道 PIN 的人仍可登录。程序退出、组件失效或系统升级后，普通 PIN 也可能重新出现。
- 该版本复用 Windows Hello 凭据提供程序。微软[提示这种方式有兼容性风险，并建议保留系统登录方式](https://learn.microsoft.com/zh-cn/windows/win32/secauthn/credential-providers-in-windows)。系统更新后请重新测试开启和退出两种状态。多人共用的电脑需要特别注意，Windows 的筛选器注册作用于整机。
- 动态码按 [RFC 6238](https://www.rfc-editor.org/rfc/rfc6238) 在本地校验，每 30 秒更新。绑定密钥由 Windows DPAPI 加密，并通过注册表访问权限限制给管理员和 SYSTEM。PinGate 将 PIN 输入转交 Windows Hello，不记录或上传 PIN。
- 实机验证覆盖 Windows 11 x64 的锁屏、取消、手机验证解锁和退出恢复普通 PIN。首次开机和多账户场景只做了模拟测试。反馈问题时请提供 Windows 版本、程序版本和错误文字，不要附带 PIN、动态码或绑定二维码。

## 构建与测试

直接使用发布包无需编译。开发者可在 Windows x64 上安装 Visual Studio 2022 的 C++ 桌面开发工具、Windows SDK 和 PowerShell 7，在**独立的源码目录**执行以下命令，避免覆盖当前正在使用的管理程序。

```powershell
git clone https://github.com/TomXGC/PinGate.git
Set-Location PinGate
.\verify.cmd
if ($LASTEXITCODE -ne 0) { throw 'Verification failed' }
.\package.ps1
```

生成的程序位于 `release\PinGate.exe`，压缩包位于项目根目录。普通构建不需要旧版 DLL。发布的 v0.11.0 包还包含 0.9.2 试用版的兼容升级资源，重新编译的文件散列会不同。

<details>
<summary>实现、测试与排查工具</summary>

- [会话判断](src/session.h) 使用 [WTS 会话信息](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/ns-wtsapi32-wtsinfoex_level1_w) 和主窗口持有的本地命名事件，核对账户、会话、锁定状态与登录时间。[登录组件](src/provider.cpp) 仅在条件符合时筛选普通 PIN。
- [本地存储](src/storage.cpp) 将绑定和限速状态保存在 `HKLM\SOFTWARE\PinGateOffline`，采用[机器级 DPAPI](https://learn.microsoft.com/zh-cn/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata) 和受限的访问控制列表。
- `verify.cmd` 包括静态分析、编译、动态码与重放测试、模拟提交与取消、私有注册表安装和回退、隐藏窗口测试以及 Hello 接口预检。可选的[二维码解码复核](tests/read_qr.py) 使用 Python、Pillow 和 zxing-cpp。
- 在构建过的源码目录运行 `.\tests\inspect-manual.ps1` 可只读检查已知发布版本。`Registration` 为 `Manual` 表示已配置手动模式，`ManualSignal` 为 `true` 表示本次会话检测到主窗口运行信号。仍应在锁屏界面核实实际入口。
- 兼容构建使用 `compatibility.cmd`，需预先将匹配的旧版 DLL 放在 `build\previous\PinGate.dll`。管理程序会校验现有组件和内嵌副本。
- 二维码编码使用 [Nayuki QR Code generator 1.8.0](https://www.nayuki.io/page/qr-code-generator-library)，[MIT 许可声明](third_party/qrcodegen.h) 随源码和发布包提供。

</details>
