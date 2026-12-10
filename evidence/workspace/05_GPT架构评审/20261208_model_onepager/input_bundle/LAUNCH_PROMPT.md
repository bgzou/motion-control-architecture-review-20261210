# LAUNCH_PROMPT（短版启动语）

把下面这段发给网页版 GPT（开启联网/浏览），让它自己读仓库：

---

仓库（公开）：**https://github.com/bgzou/motion-model-onepager-20261208**

我要做一页技术汇报 PPT：**AS2-W 轮足机器人需要哪些运控模型、每个模型用什么方案、核心模型现在固定了哪些参数、开发走到哪、下一步靠什么拉开差距。**

请你：

1. 先读仓库里的 `00_READ_ME_FIRST.md`，再按它给的顺序读 `02_CONTEXT_BRIEF.md` → `03_WHAT_MODELS_WE_NEED.md` → `04_FIXED_PARAMS_AND_PROGRESS.md` → `05_COMPETITIVENESS.md` → `06_OUTPUT_SPEC_HTML.md` → `07_EVIDENCE_MAP.md` → `08_OPEN_QUESTIONS.md`；需要时查 `data/` `docs/` `reference/`。
2. 按 `01_PROMPT_FOR_GPT.md` 交付**一个自包含 HTML**（`AS2W_MOTION_MODEL_ONEPAGER.html`）：七个部分（结论 / 模型地图 / 方案 / 参数 / 进展 / 竞争力 / 附录文案），零外部依赖、`file://` 可开。
3. **重点是文案**：每个区块给"标题句（≤40 字）/ 支撑句（≤120 字）/ 数据点（≤3 个）"，我可以直接抄进 PPT；**排版你不用管**，把 HTML 做好看、能当参考就行。
4. 先回答 `08_OPEN_QUESTIONS.md` 里的 15 个问题（结论 → 依据 S# → PPT 措辞），再给 HTML。
5. 遵守三态（已部署/已训/待建）与证据角标（S1–S14），不要编数字；外部论文只作"外部锚点"。

最后告诉我：**如果这一页只能保留 6 个元素，你保留哪 6 个，为什么。**

如果哪份文件读不到，直接说 `UNKNOWN`，不要猜。
