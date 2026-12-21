# MOAERange

从 `MOLockRange` 拆出的独立发布：**按目标 AttachEffect 给攻击方增加射程**的 32 位 Syringe 扩展。  
DLL：`MOAERange.dll`。它与 `MOAirCombat`、`MOEngineerRepair` 分开构建、分开安装，三者的
hook 地址互不重叠，可以同时放在游戏根目录使用。

## 功能

在攻击单位的 `[TechnoType]` 里写：

```ini
[BASS]
RangeBonus.Versus.USDataLockAE=2
```

攻击带有符合条件 `USDataLockAE` 的敌人时，攻击方射程 +2 格。`USDataLockAE` 只是示例，
可换成任何 Phobos `AttachEffectType`。判定、有效期限、发布方资格与详细示例见
[docs/range-bonus.md](docs/range-bonus.md)。

- 加成只作用于已有正射程；不增加伤害/视野，不改最小射程。
- 由友方/盟友施加且仍生效的 AE 才有效；同一目标的多个 AE 取最大值；切换目标重新判定。
- 覆盖候选目标射程、地面及飞机接近、飞机射击位置和攻击时序共 5 个入口。

## 目录

```
build.py          校验、编译、运行 32 位测试、可选安装
lock_range.cpp    独立的射程加成实现
range_test.cpp    射程加成的 32 位回归
syringe_abi.h     32 位 Syringe ABI
docs/             用法与维护文档
examples/         配置片段
```

## 构建与测试

克隆到 `<游戏根目录>` 下的任意子目录（构建脚本会向上找 `gamemd.exe`）：

```powershell
git clone https://github.com/LiuHang993/MOAERange.git MOAERange
# 在游戏根目录运行；Phobos 夹具路径可指向自己合法持有的两版 Phobos.dll
python -B MOAERange/build.py `
  --legacy D:\path\to\B48\Phobos.dll `
  --alpha2 D:\path\to\alpha2\Phobos.dll

# 通过测试后再安装到 <游戏根目录>/MOAERange.dll
python -B MOAERange/build.py --legacy ... --alpha2 ... --install
```

> 如果游戏根目录里已有旧的合并版 `MOLockRange.dll`，请先移走或删除：它与拆分 DLL 的 hook 重叠，不能同时安装。

依赖 Python 3、`pefile`、`capstone`、支持 i386 的 MinGW-w64 和 Windows 10 SDK 的
x86 `kernel32.Lib`。编译器不在 PATH 时用 `--bin <mingw-bin>` 指定。脚本会在修改
DLL 前校验 `gamemd.exe` 与两版 Phobos 的 SHA-256、检查 5 个 hook 字节和所有已加载
DLL 的 hook 是否冲突，然后用两个版本夹具和未知版本安全拒绝模式运行 32 位测试。

| 宿主 | SHA-256 |
|---|---|
| `gamemd.exe` | `7cd005d263fde203d9c84548200a057a8df61d724da3c6bd1e521eeb61cd0747` |
| Phobos B48 | `517aea49a65508cc5bd5230e4d7006d5ba28280046e49892e84e3e26545a3f4f` |
| Phobos 0.5.0.0-alpha2 | `923d0f72e0149ee4196c0a79612a90877039e9bd6e2e716b6f29570ff270a5c7` |

## 状态

32 位离线回归通过；**未完成真实对局/联机实测**。hook 与偏移绑定到上表构建；
更换引擎时必须按 [docs/development.md](docs/development.md) 重新核对。
本仓库不包含游戏、Ares、Phobos、Syringe 或任何游戏资产。

代码与文档以 GPL-3.0-or-later 发布，见 [LICENSE](LICENSE)；
详见 [原合并仓库](https://github.com/LiuHang993/MOLockRange)。
