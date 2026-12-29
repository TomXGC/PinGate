# PinGate Offline 0.11.0 · 手动锁屏保护

[下载 Windows x64 压缩包](https://github.com/TomXGC/PinGate/releases/download/v0.11.0/PinGate-Manual-0.11.0-x64.zip)　·　[发布说明与 SHA-256](https://github.com/TomXGC/PinGate/releases/tag/v0.11.0)　·　[构建与测试](#构建与测试)

PinGate 为 Windows 的本机锁屏增加离线手机验证。启用手动模式后，打开主程序，按 **Win + L** 锁屏，解锁时需输入 Windows Hello PIN 和 Microsoft Authenticator 生成的 6 位动态码。程序不随开机启动，退出后恢复普通 PIN。

> **安装前请先确认有可用的系统登录方式。** 这是未签名的实验性 Windows 登录组件。请先在可恢复的环境中试用。它只保护绑定账户的锁屏 PIN，重启、注销后的登录和其他验证方式不会被拦截。

| 主窗口状态 | 在本机按 Win + L 后 |
| --- | --- |
| 未打开、已退出、注销或重启 | 普通 PIN 可直接使用 |
| 显示「试用中」 | 手机图标和普通 PIN 共存，能跳过手机验证 |
| 显示「手动保护运行中」 | 正常情况下仅通过 PinGate 提交本账户的 PIN，另需 6 位手机码。最小化不影响保护 |
| 模块不匹配、系统接口异常或无法确认会话 | 不能保证 PIN 保护生效，请检查实际入口并保留重启登录方式 |

## 日常使用

1. 解压发布包，保留其中的 `PinGate.exe`。双击它打开主窗口，已绑定的手机继续使用 Microsoft Authenticator 中 **PinGate / Windows** 的动态码。只打开管理页不会开启保护。
2. 启用手动模式后，保持主窗口运行即可，也可以点「最小化」。按 Win + L 后，确认没有普通 PIN 入口。通过手机图标输入 Windows PIN 和 6 位动态码。如果取消手机验证，仍应停留在锁屏界面。
3. 点主窗口「退出」或右上角 ×，下一次锁屏即恢复普通 PIN。关闭「管理设置」窗口只会关闭设置页。下次需要保护时重新打开主程序。
4. 不设紧急码。如果手机无法使用或插件出错，重启后在没有主程序运行的情况下用原 PIN 登录。重启可能丢失未保存的工作。之后可通过「管理设置」恢复试用，或卸载并重新绑定。确认卸载成功再从手机删除条目。
5. 看不到设置按钮时，可在程序所在文件夹运行 `.\PinGate.exe --manage`，需要管理员授权。此命令只打开设置。

## 第一次配置或验收

- 新安装时先用当前管理员账户的原生 PIN 登录，运行主程序，选择「进入绑定设置」并同意管理员提示。点「绑定并试用」，在手机用「其他帐户」扫描二维码，输入六位码。二维码含密钥，不要分享、截图或发到聊天中。扫码体验生成的是临时 Test 条目，不能当作正式绑定。
- 升级现有 0.9.2 试用版使用附带相同旧 DLL 的管理程序进行原地更新。不会修改 Windows PIN、添加账户或改变已绑定的手机条目。继承绑定时无需重复安装。
- 先关闭主程序并验证普通 PIN，再打开主程序按 Win + L，选择手机图标，验证「取消后仍锁定」及「用新码成功解锁」。切勿反复尝试错误 PIN。
- 在手机码成功后 10 分钟内保持主窗口打开，点「管理设置」，必要时点「刷新状态」。验证过两个入口后，点「启用手动模式」，按实际测试结果勾选两项并确认。程序需要当前会话信号及近期手机码通过记录。Windows 的最近登录方式可能一直显示原生 PIN，无法单独证明解锁结果。
- 启用后再做一轮。主窗口运行时，应没有普通 PIN 可直接解锁。退出后应恢复普通 PIN。任何一步发现可绕过的入口，请把保护视为未生效。系统大版本更新后也应复核。

## 范围和限制

- 这是针对本机绑定账户 **锁屏 PIN** 的试验性未签名组件。不会阻止他人重启、注销后用 PIN 登录，也不拦截密码、面部、指纹、安全密钥、远程桌面、UAC 或其他提供程序。掌握管理员权限或能结束应用的人可能关闭保护。本软件无法保证所有 Windows 登录方式都强制二步验证。
- Windows Hello 在准备好提交数据后，插件才显示手机验证框。最终 PIN 验证由 Windows 执行，错误 PIN 仍可能先触发手机提示。未通过手机验证就不会提交 PIN 数据。Windows 锁屏上的普通 PIN 是否确实消失，仍需用户实测。
- 每 30 秒换码，允许前后各一个时间步。已经用过的时间步不能重复，包括绑定时、Windows 最终拒绝 PIN 或刚完成的解锁。连续 5 次不匹配后开启冷却，最长 5 分钟。验证框 90 秒超时。无法使用时先确认手机和电脑时间同步。
- 本程序复用 Windows Hello 凭据提供程序。微软[不建议包装系统凭据提供程序，并建议保留系统恢复途径](https://learn.microsoft.com/zh-cn/windows/win32/secauthn/credential-providers-in-windows)。筛选器是系统范围的组件，仅对已锁定且匹配绑定账户的当前控制台会话生效。其他具名用户的原生 PIN 磁贴会转交 Windows，但多账户行为尚未实测。

## 构建与测试

在 Windows x64 上安装 Visual Studio 2022 的 C++ 桌面开发工具和 Windows SDK。使用 PowerShell 7，在单独的源码目录中运行以下命令。请勿在正在使用的程序目录里重新编译，否则会覆盖与已安装组件匹配的主程序。

```powershell
.\verify.cmd
if ($LASTEXITCODE -ne 0) { throw 'Verification failed' }
.\package.ps1
```

输出文件为 `release\PinGate.exe` 和 `PinGate-Manual-0.11.0-x64.zip`。普通构建不需要旧版 DLL。可选的独立二维码测试使用 Python、Pillow 和 zxing-cpp，运行方式见 [测试脚本](tests/read_qr.py)。

离线测试覆盖动态码、重放与限速、模拟凭据提交、取消、账户与会话隔离、临时注册表安装和回退。实机验证覆盖 Windows 11 x64 的锁屏解锁、取消后保持锁定、手动模式隐藏原生 PIN、退出后恢复普通 PIN。首次开机与多账户环境只做了模拟测试。

## 技术实现与限制

- [Windows 10 起首次登录和解锁可能使用相同的场景值](https://learn.microsoft.com/en-us/windows/win32/api/credentialprovider/ne-credentialprovider-credential_provider_usage_scenario)。组件还通过 [WTS 会话信息](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/ns-wtsapi32-wtsinfoex_level1_w) 检查本机控制台、锁定状态、所有者及登录时间。没有匹配的本次登录信号时，既不展示手机入口也不筛除普通 PIN。
- [Windows 本地命名事件](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createeventexw) 由主窗口持有，退出时复位并释放。普通启动不要求提升权限，不创建启动项、服务、计划任务或常驻系统守护程序。筛选器配置会保留，只有上述条件满足时才改变锁屏 PIN 入口。
- 6 位 [RFC 6238](https://www.rfc-editor.org/rfc/rfc6238) 动态码在本地通过 Windows CNG 校验。160 位绑定密钥、目标账户、计数器和限速记录以机器级 DPAPI 加密，存于 `HKLM\SOFTWARE\PinGateOffline`，权限仅管理员和 SYSTEM。[机器级 DPAPI 须配合访问控制](https://learn.microsoft.com/zh-cn/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata)。插件将系统 PIN 字段转交给 Hello，不记录、不上传、不解析 PIN 或 Windows 提交包。取消或超时时清零并释放本次提交。
- Windows x64，Visual Studio 2022 C++ 桌面工具和 Windows SDK。运行 `verify.cmd` 构建并测试普通安装包。兼容升级包通过 `compatibility.cmd` 构建，需预先在 `build\previous\PinGate.dll` 放置对应的已验证旧版 DLL。程序逐字节校验现有 DLL 和内嵌副本后才更新。重编译会改变散列，请在独立副本中进行，妥善保留已安装版本的程序。
- 在本机登录用户的 PowerShell 里运行 `tests\inspect-manual.ps1`，可以只读检查配置、当前会话和主窗口信号。`Registration` 为 `Manual` 且 `ManualSignal` 为 `true` 才预期强制锁屏 PIN 加手机码。`tests\inspect-trial.ps1` 检查注册、已知版本和筛选器。手动模式配置后出现筛选器属于预期，不代表主程序正在运行。普通账户可用 `build\session.exe` 检查当前主窗口信号。测试仅使用合成数据、私有注册表配置单元和隐藏测试窗口，不读取用户屏幕。
- 通过 `package.ps1` 校验内嵌 DLL、生成 SHA-256 清单并复核压缩包。二维码由 [Nayuki QR Code generator 1.8.0](https://www.nayuki.io/page/qr-code-generator-library) 编码，MIT 声明随包提供。
