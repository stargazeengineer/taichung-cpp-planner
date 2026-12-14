# 台中行程最佳化｜C++ WebAssembly Edition

C++17 實作所有專題資料、起點配對、演算法、表格、圖表、HTML 內容及 CSV/JSON 匯出。HTML 由 C++ 產生，CSS 控制樣式，JavaScript 僅處理瀏覽器事件、Web Worker 傳輸、Leaflet 地圖與下載。沒有 Python/Streamlit 應用程式或 Python 後端；Emscripten 工具鏈內部可能使用 Python 等工具，此非專題應用程式語言。

## GitHub Pages 部署（建議開新 Repository，保留舊 Streamlit 版）

1. 解壓縮專案，在 GitHub 新建 repository，例如 `taichung-cpp-planner`。免費 GitHub Pages 通常使用公開 repository；不要上傳私密資料。
2. 將專案根目錄的檔案和資料夾上傳，尤其 `src/`、`web/`、`build.sh`、`test.sh`、`test_wasm.cjs` 與 `.github/workflows/pages.yml`。**不要只上傳 ZIP，也不要上傳舊 Python 檔案或 `.exe`。** 若網頁上傳工具漏掉隱藏資料夾，手動以 Add file → Create new file 建立 `.github/workflows/pages.yml`，貼入本專案的完整內容。
3. Repository → Settings → Pages → Build and deployment → Source 選 GitHub Actions。
4. 到 Actions → Build C++ WebAssembly and deploy Pages → Run workflow（branch `main`）；或推送 main 觸發。若先前自動執行失敗，完成 Pages 設定後重新執行。若 GitHub 顯示環境部署需核准，請依畫面操作。
5. 成功後，到 Settings → Pages 查看實際網址。通常為 `https://<帳號>.github.io/<repo>/`。不是舊的 `.streamlit.app` 網址。

GitHub Actions 會安裝 Emscripten SDK 3.1.74，使用 g++ 產生 index.html，使用 em++ 產生 planner.js / planner.wasm，執行 C++ 測試及 Node WebAssembly 整合測試，最後發布 `dist/`。GitHub Pages 只能服務靜態網站，不會執行原生 C++ 後端；本專案靠 WASM 在使用者瀏覽器內執行。若部署失敗，請查看 Actions 的第一個失敗步驟；請確認上述資料夾完整、Pages Source 正確及 GitHub Actions 啟用。

官方文件：
- https://docs.github.com/en/pages/getting-started-with-github-pages/using-custom-workflows-with-github-pages
- https://emscripten.org/docs/getting_started/downloads.html
- https://leafletjs.com/reference.html

## 本機執行

需要支援 C++17 的 g++、Emscripten SDK（em++）、Bash 與 Node.js。Windows 建議使用 WSL2（Ubuntu）或相容 Bash 環境。

安裝 Emscripten SDK 後，在 shell 啟用 `source /你的路徑/emsdk/emsdk_env.sh`，在本專案根目錄執行：

```bash
bash build.sh
bash test.sh
npx --yes http-server dist -p 8080
```

用瀏覽器開啟 `http://localhost:8080`。不要雙擊本機 index.html：Web Worker/WASM 需要 HTTP 網站環境。首次使用 npx http-server 需網路安裝；也可用 VS Code Live Server 開啟 dist 目錄。地圖需網路載入 Leaflet/OpenStreetMap，不需 API key。

只有 g++ 也可以測試 C++（不需 Emscripten）：

```bash
mkdir -p build
g++ -std=c++17 -O2 src/app.cpp -o build/planner
build/planner --preview 'name|s88|24.137|120.687|9|11'
build/planner --solve '2|0|custom|0,3,6,7,48|name|s0|24.137|120.687|9|11' > result.html
bash test.sh
```

原生 CLI 的 `--solve` 會輸出結果 HTML 片段；`--page` 產生初始網頁。輸入欄位依序為天數、成本上限、模式、逗號分隔景點 ID、起點模式、地點代號、緯度、經度、X、Y。

## 專案結構

```
src/
  model.hpp       Spot、PlanStep、UserConfig、景點資料、距離矩陣、tryVisit
  dfs.hpp         原本 DFS + Branch & Bound + Memoization / Greedy seed
  greedy.hpp      原本獨立 Greedy 及效能統計
  bfs.hpp         原本 FIFO BFS 及狀態限制
  locations.hpp   中文名稱、經緯度及搜尋別名
  app.cpp         C++ UI、起點配對、驗證、演算法介面、SVG、HTML、匯出
  tests.cpp       C++ 自動測試
web/
  style.css       網頁版面及高對比卡片（無 Python）
  bridge.js       瀏覽器事件、地圖、匯出
  worker.js       與 WASM C++ 引擎交換字串，避免阻塞 UI
.github/workflows/pages.yml  自動編譯、測試及部署
build.sh          建置原生頁面產生器及 WebAssembly
test.sh           原生 C++ 測試及（有 WASM 時）Node 整合測試
test_wasm.cjs     WebAssembly 整合測試
```

## 模型與功能

預設仍是原本 28 景點、2 天、宮原眼科 (9,11)、不限成本，與先前實驗一致。新增中興大學（ID 130，模型 (9,12)，建議的模擬營業/停留/人潮參數）作為第 29 個選配景點；可選全部 29 景點或自訂，也可以直接選中興大學為起點。台中車站原本 ID 88，(10,11)，不重複新增。經緯度比對使用 Haversine 直線距離，包含新增中興大學。未知地點可輸入經緯度；沒有任意地址線上地理編碼。手動 XY 同座標多景點時採第一筆作地圖代表，模型計算相同。

保留 V2 的原始 24 個概略地理定位及常用地標，另加入中興大學概略位置（24.12408,120.67506）。ID 83、99、116、120 仍無可靠位置，保留演算法資料但不在真實地圖標記。底圖 © OpenStreetMap contributors（https://www.openstreetmap.org/copyright）。地圖只是視覺化；不代表道路導航、不影響模型成本，需網路。資料位置來源沿用 V2 README（另見 `location_sources.md`）。

- 目標：先最大化景點數，再最小化總成本 = 人潮 + 3×距離。成本是模型分數，不是台幣；人潮為模擬分數，非即時數據。
- 每天 09:00–21:30；4 分鐘/km。模型保留固定最早可開始時間、每天重設出發點、不計返回路程。無指定邊使用曼哈頓距離 × 2.5 km。
- DFS 和 BFS 各 5 秒上限；BFS 同時限制最多 500,000 個保留狀態，DFS Memoization 最多 500,000 筆（達快取上限後仍搜尋）。TIME LIMIT / STATE LIMIT 不保證全域最佳解；COMPLETE 代表按目前模型與浮點容差完成搜尋。Greedy 不保證最優。
- 三種算法各自計時；DFS 包含 Greedy seed，Greedy 自己另跑；不含前端渲染/編譯。不同節點計數定義和資源限制不能視為完全相同工作量。正式報告請同環境多次重複，瀏覽器 WASM 和原生 C++ 時間不可混用。
- 網頁包括高對比卡片、景點/天數/預算、起點搜尋、每日行程與 SVG 時間軸、真實台中地圖、三算法比較、搜尋效能、未安排清單、CSV 與 JSON 匯出。改為固定清楚淺色卡片，避免深色主題白字問題。

## 本次驗證與限制

原生 g++ C++17 實測通過：5 景點 BFS/DFS 均 182.2；10 景點 DFS 659.4；預設 Greedy 7/28、323.1；預算、起點、NCHU、行程合法性、輸入驗證。預設 DFS 實測 13/28，BFS 5/28（時間/狀態限制，實際依裝置而變）。JS 語法檢查通過。

製作環境無 em++ 且無法下載 SDK，因此尚未在此環境實際編譯 WASM、執行完整瀏覽器引擎或部署 GitHub Pages。已準備 GitHub Actions 建置與測試；第一次部署請確認 Actions 測試全部成功。未上傳任何使用者 GitHub repository。
