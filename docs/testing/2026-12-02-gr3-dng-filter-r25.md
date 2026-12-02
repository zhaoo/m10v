# R25 DNG滤镜测试记录

状态：完整 R25 候选已生成，381 处安装点经独立校验；最终 BIN 离线回归已完成。真机未测试。

范围：全局DNG滤镜，默认关闭；原厂DNG白平衡、元数据与内嵌预览分离，JPEG与取景继续所选滤镜；开启保留R24效果。保留光标即切卷、裁切蒙版、五项调参和逐卷最终白平衡偏移。

原生ISP分别处理RAW+JPEG所需的原厂预览与滤镜JPEG；CPU仅复制已编码预览及160×120 RGB缩略图，不读取或调色24MP CFA。JPEG独拍及开启DNG滤镜时保持单次原有处理路径。资源8原生池拥有保留区，原生Store完成后释放，未增加自定义堆所有权。

诊断：430 dng.filter.save，431 dng.capture。431字段依次为recipe、索引、值A、值B：索引0=phase/body，1=generation/reserve_bytes，2=result/stock_si。phase 1准备、2原厂处理、3滤镜处理、4仅RAW完成、5错误、6沿用原行为。body按DNG1 policy的位字段编码。

真机重点：关闭/开启×JPEG/DNG/RAW+JPEG；机身WB与两卷独立WB对照；DNG内嵌RGB/小/大预览、元数据、CFA无损一致性；胶卷计数、重启设置、连续三张及原厂正负片同条件性能。缺少真机样张，不能由ARM模拟替代。

预览保留异常：本张完整走原厂 JPEG+DNG，保留原请求数量、原生计划、原生清理与已领取胶卷 generation，清除本张滤镜身份/配方，431记录stock-fallback及负错误码。此时本张JPEG也不带滤镜，下一张重新初始化。没有增加自定义取消消息、跳过清理或无界等待。原厂资源池不足仍沿用既有等待/重试。

## 最终离线结果

最终固件SHA256：`b0ed6a492eecda532cfd71247dfb9ef2e10e26ab2b11c1a13ca2de48621dcbe6`；381处安装点通过独立审计。

最终交付BIN实际运行：关键ARM检查22/22、Node独立审计7/7；相同冻结源码的DNG组件58/58。

同冻结源码的前置身份候选已运行与R24相同的196项功能回归：194通过、2项既有失败，无跳过、无新增失败。随后打包校验发现胶卷渲染身份填错，修正为实际FILMS.M10的规范renderer指纹。独立比较完整decoded固件证明：仅两处32字节身份数组、两处4字节日志build-ID数据及严格计算的尾校验和变化，所有其他指令、地址、数据、85项纹理及资源逐字节相同。因此196项记录作为代码等价的继承覆盖，不称最终交付BIN实跑196项；最终22项、Node7项及匹配的新SERVICE测试另行实际执行。可复现证据见delivery-identity-logtag-equivalence.json/.md。

既有失败与R24一致：
- `test_owned_raw_make_and_writer_follow_the_processed_film`最后要求event139日志，而controls诊断范围有意抑制该日志；ISP与身份断言先已通过。
- `test_legacy_slots_and_unknown_values_cannot_select_a_film`沿用旧胶卷目录断言，当前目录已有对应胶卷身份；本次保留目录。

独立审查发现的原厂颗粒参数高字节残留、异常日志边界均已修复；旧BIN可复现、新BIN回归通过。新增DNG431最多一次batch/曝光，位于原生JPEG完成等待及缓存维护之后；其他既有trace独立保留。任务入口、ISP与Live无新增SD日志。

打包及解包结果见外部package-verification.json与包内SHA256SUMS。真机成片、DSP/DMA缓存、SD异常、瞬时回放、连拍与耗时尚未验证。RAW+JPEG关闭DNG滤镜需额外一次原厂预览处理，实际耗时待机测。
