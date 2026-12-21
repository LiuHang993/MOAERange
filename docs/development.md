# MOAERange 开发与维护

## 构建校验

`build.py` 校验 `gamemd.exe` 的 SHA-256
`7cd005d263fde203d9c84548200a057a8df61d724da3c6bd1e521eeb61cd0747`，以及两版
Phobos 的 SHA-256：

- B48 `517aea49a65508cc5bd5230e4d7006d5ba28280046e49892e84e3e26545a3f4f`
- 0.5.0.0-alpha2 `923d0f72e0149ee4196c0a79612a90877039e9bd6e2e716b6f29570ff270a5c7`

运行时会检查 Phobos PE 的 timestamp / `SizeOfImage` / CodeView GUID，并要求导出
`AircraftClass_MissionAttack_WeaponRangeCheck2`。`SyringeHandshake` 校验
`gamemd.exe` 文件大小、时间戳和 CRC。不匹配的宿主会安全停用射程扩展，不会崩溃。
`build.py` 用 `pefile` 和 `capstone` 检查 hook 原始字节、指令完整性和 hook 重叠。

## 偏移与 hook

| 项目 | B48 | 0.5-alpha2 |
|---|---:|---:|
| `TechnoExt` 在 TechnoClass 中 | `0x34C` | `0x18` |
| `TechnoExt::TypeExtData` | `0x0C` | `0x18` |
| AE 列表首指针在 TechnoExt | `0x20` | `0x2C` |
| AE discarded 标志 | `0x45` | `0x49` |

`TypeExtData::OwnerObject` 在 `+0x04`，TechnoType ID 在 `type+0x24`。
TechnoClass 的所属方（House*）在 `+0x21C`，当前目标在 `+0x2B4`；House 的结盟位图
在 `+0x5788`，House 的数组索引在 `+0x30`。AE 的 type/sourceHouse/target 分别在
`+0x18`、`+0x20`、`+0x28`，活动标志在 `+0x33`。`CCINIClass::INI_Rules` 指针在
`0x887048`，`ReadInteger` 在 `0x5276D0`。每格 256 lepton。

| 回调 | 地址 | 原始字节 |
|---|---:|---|
| `LockRangeTarget` | `0x6F72E3` | `8b83a0000000` |
| `LockRangeGroundApproach` | `0x4D56E6` | `81ff00020000` |
| `LockRangeAirPosition` | `0x419808` | `8d4c24708bf8` |
| `LockRangeAirApproach` | `0x418131` | `8b86b4020000` |
| `LockRangeAirTiming` | `0x418BAE` | `0500040000` |

`LockRangeAirApproach` 用私有 `Registers` 帧调用 Phobos 的
`AircraftClass_MissionAttack_WeaponRangeCheck2` 以保留其倍率；只在 Phobos 已拒绝原
距离检查时介入，并保留实时距离与原始寄存器。

## 测试与更新

`range_test.cpp` 以模拟的 TechnoClass、AE 列表、House 结盟位图与 INI 读取器，调用
真实 DLL 导出回调，覆盖：单位和标记的格数、各发布方资格（自己/盟友/敌人/第三方）、
过期和丢弃标志、多标记取最大、切换目标、地面和飞机接近边界、溢出保护。测试
还以真实 Phobos 导出函数验证飞机接近分支。构建脚本分别用 B48、alpha2 以及更改
CodeView GUID 的 unknown 夹具运行测试；unknown 必须返回安全停用。

更新引擎时的步骤：

1. 不要只改哈希。从匹配的 YRpp/Phobos 源码重新核对全部偏移、函数签名和 hook 上下文。
2. 同步修改 `lock_range.cpp` 的 `Layout`/版本检查和 `build.py` 的 `SITES`、`PHOBOS`、
   `EXPECTED` 以及 `range_test.cpp` 的测试夹具。
3. 确认回调长度覆盖完整指令、无相对分支，并且与 Phobos/Ares 等其他 DLL 不重叠。
4. `python -B build.py --legacy ... --alpha2 ... --install` 全部通过后才分发。
5. 更新本文件和 README 的支持版本表。所有验证均为离线测试，实机与联机效果仍需复核。
