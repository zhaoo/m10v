# R22 五项胶卷参数工作记录

Spec: ../superpowers/specs/2026-12-01-gr3-five-native-adjustments-design.md
Plan: ../superpowers/plans/2026-12-01-gr3-five-native-adjustments.md

在 develop /14b0d9b 基础叠加 R21。R21 已交付的 ZIP 保持不动，五项追加在新 R22。只允许串行 nice19 /数值库单线程，无活动子代理；最后单独做作者复核，用户 CPU 发热约束优先于另起审查任务。不提交、不推送、不部署。

已完成代码草案：

- 五个 signed slider(-4..+4) 以 native indices0..8、neutral4 编码，zero packed=neutral，20bit。
- 相机新双页 composite journal M10VT0A/B.BIN（U1..6 各自新双页），236B，内嵌原 public state184；旧 M10V7/U 档文件保留，第一次无新档时中性回退。保存/重置与五项同一条记录；换槽按 film+bank 搬运；新卷默认中性。
- cache 的 private id/bank 改 uint16，新增 packed32，占用和 target/hash offset 不变。UI lifecycle 读盘并发布，producer 无盘读。
- Fn 五项 ID30..34，标题复用原厂中文资源 pairs(2,3,0,6,14)，row displays signed values。D76/75/314/315/328/291 使用 mono list 隐藏 saturation。
- 原厂 decoder536db9d4 return hook 接入(原始e8bd87f0)。只接私有 Still/Live vtable；参数 offsets1e4/1e6/1e0/1ee/1f6。Live+214 冻结本次更新。SI pool 仅 photo-recipe GRIII 扩16B至74340，保留原176B recipe tag；每张 producer 冻结 packed/generation/check，clear/checkout/return 清除。清晰度在原 planning 前写本张 SI794 并 arm request24，HDF/blur 保留既有优先级。
- Native源码指纹/manifest包含新 .h/.inc，新增运行时 field/range/record/extent说明；R22 packer使用对应标题，沿用R20日志文件ABI。detail.change参数30..34解码为中文+有符号值。

验证至今：

- codec tests2 pass；初始不存在文件时编译红灯 /tmp/m10v-five-red.log。
- 使用旧R21最终BIN，新五项Fn测试按预期失败(native defaults0 !=4)，/tmp/m10v-five-arm-red.log。
- camera/detail单元ARM编译-Werror通过。
- 新Fn测试fixture的FS只在236B记录时取8:192 state，184B保持原样；旧测试覆盖保留。
- 新 tests/test_gr3_five_controls_arm.py 增加Fn跨卷/失败回退/reset/captions/mono及真实producer→原厂decoder→Still→encoder链路、queued UI失效后本张参数冻结、原厂Standard参数对照。尚待新产物实际运行。
- 新增API未改公共m10v_library.h；避免无关SD renderer/record合同更新。generate_gr3_sd_contract --check通过。
- 中间构建代码预算超94B/78B，被门禁拒绝。正在通过消除重复range/lease遍历压缩新增辅助函数，未增大预算或删保护功能。

状态：代码与离线回归完成，正在封装诊断包；尚未设备验收。

后续布局决定（均待最终产物回归）：

- 新 ISP 五项参数独立 4KiB 有界只读组件；主 ISP 原 67584B 界限保持，完整 runtime 仍受同一 0x55000000 终点约束。主色彩模块内通过三个显式导入调用；manifest 记录新组件/主模块边界，Node 独立核对参数 decoder wrapper。
- private Fn 原 kind0 是构造器确定值，其余原厂 kind 不返回私有表。仅 photo-recipe 五项候选将重复的46行表缩为1行，并在 C slot gate 拒绝非0 kind；原厂原表不动。Node 重建行/标题/ID/slider 指令比对，新 ARM 用例覆盖 kind1/11/35/45/255 回原表。
- 原 texture compact 后仍超过固定资源起点约44B。新增无损复用：8个1536B全零Y-negative字段不再另外存一份，而指向已有 leak_left_narrow_cb_field_vertical_nv12 中经完整字节验证的全零区（offset5632）。新 compact bytes11268096、sha f3ea03e2eb934f8a3d01e3955eb6b69d6155a607ae76b5525b9cbdacd3141efb；base54223000。印字 base54ce2000、总RTOS终点55000000不变。Node重新展开全部85个字段，仍必须得到原完整纹理sha fd542db...d23。renderer仅允许精确 pinned pair(54bfc600/1536/32/16/64，parent54bfb000/49152/128/256/128)只读alias，其他部分重叠仍拒绝；新增单测红转绿3pass。
- 新 journal 文件名改由局部 stack pattern 生成，减少重复常量；无全局写缓冲，路径不变。
- Roll 临时槽 getter 允许已验证 roll_crc/sequence；只有 film+bank 同身份才读原槽调整值，临时其他卷固定中性，避免串参。
- 新测试还覆盖真实 composite loader、重启cache清空恢复、坏页回退、原厂 U1 保存/切换、失败保存滑块回退和默认reset。待新产物运行。

当前完整构建会话44193，目标native-dev；在此构建之后不要修改 fingerprint 源码，先运行新产物测试。完成前预期仍可能有失败，不可称作已完成。

最终复核与修正：

- native-dev 生成成功，355 Hook 校验。五项专项28项通过；旧功能102项初跑出现20个扩展Fn子用例FS桩仍限定184B、新composite读回用例桩限定184B，以及关闭预览配置的源码清单错误。补齐236B路径/旧档迁移断言、复合CRC UI操作500K有限指令上限（其他模拟调用仍120K），修复所有构建配置登记新源码；后续11项专项全部通过。没有取消跨卷、存储、旧档或拍摄断言。
- 作者复核发现：清晰度归零后立即拍照可能复制上一帧SI794非中性值。用最终BIN实际producer复现 b08!=b04，日志 /tmp/m10v-r22-neutral-red.log；freeze现在对中性/非中性均显式写本张SI794，非中性才额外arm原厂请求。
- 新SI extent仅在显式 M10V_FILM_ADJUST=1 下接受；GRIII photo-recipe构建设置该标志，其他机型/配置沿旧extent。独立roll observer编译也根据真实adjust helper导入传递标志。把roll ARM fixture更新为候选manifest真实SI extent后复现旧观察器不认扩展池的失败(/tmp/m10v-r22-roll-tail-red.log)，补齐该观察器编译能力，待最终回归确认。
- 中间 native-dev / native-delivery / native-delivery-v2 不交付。
- 新最终 native-final 已构建：BIN b1231fc9da920e8f00dcef7d21f4830de23b2eb7277ebf7661f6000cd5e23c49，47652200B，355 Hook；最终回归会话67073，日志 /tmp/m10v-r22-final-regression.log，尚在执行。
- 打包 source.patch 新增收集 manifest 中未跟踪的真实编译源码与本轮测试/设计记录，排除历史未跟踪私人文档；前后内容比对覆盖这些新文件。

最终证据：

- 最终 native-final 的135项相关ARM/构建/存储/蒙版/跨卷回归全部通过，/tmp/m10v-r22-final-regression.log。包含上述清晰度中性值与真实SI尺寸的胶卷存储回归。
- 60款普通胶卷 x 两组五项极值（黑白饱和度保持中性），共120配置，通过真实producer→Still→原厂完成校验→零CPU像素编码入口；/tmp/m10v-r22-extremes.log 的第1项通过。该运行另有一条日志解码单测误取返回tuple的错误，已修正测试索引，之后8项host/封包检查全部通过(/tmp/m10v-r22-host-green.log)；未重复运行已通过的120配置以减少CPU压力。Charmera/像素及两款彩虹特殊空间路径不计入“普通卷零CPU”结论。
- 12项Node配置/逐卷设置/SD合同检查通过(/tmp/m10v-r22-node-focused.log)。初始Node全套已有71失败，未宣称全套绿色。
- 最终再次fetch main/develop，均仍为14b0d9b1cf46e33a423b65d6c7155ae48539f383；本地develop同SHA，保留所有已有未提交改动。
- 本次为作者串行复核。未新增审查代理，遵守用户CPU降载要求；实机LCD、画质、即时回放和连拍性能仍待用户验证。HDF/模糊沿原有空间处理优先级。
