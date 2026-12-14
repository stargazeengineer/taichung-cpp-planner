### 位置資料參考

經緯度僅為約略位置（自行車道及商圈取代表點），不是精確入口。資料來源：

- 台中市政府觀光景點開放資料索引：https://data.gov.tw/dataset/85008 （下載端點此次無法讀取，未宣稱已匯入該資料集）
- 交通部觀光局景點資訊彙整（宮原眼科、第二市場、審計新村、逢甲、歌劇院、台中公園、草悟道、彩虹眷村、秋紅谷）：https://www.iot-sky.com/iot/scenicspot?sel_city=%E8%87%BA%E4%B8%AD%E5%B8%82
- 交通部觀光署（國美館、梧棲漁港、谷關、科博館、霧峰林家、亞洲大學美術館）：https://www.taiwan.net.tw/ 、 https://www.tad.gov.tw/m1.aspx?id=A12-00667&sNo=0001112 、 https://www.tad.gov.tw/m1.aspx?id=A12-00664&sNo=0001016
- 其他代表座標： https://data.bluezz.tw/c.php?id=47996 、 https://data.bluezz.tw/c.php?id=26675 、 https://www.flowerjs.com.tw/?page_id=3727 、 https://shaoweiwu088.pixnet.net/blog/posts/15343022541 、 https://en.wikipedia.org/wiki/Taichung_railway_station 、 https://en.wikipedia.org/wiki/Taichung_HSR_station 、 https://en.wikipedia.org/wiki/Chungyo_Department_Store 、 https://tw.near-place.com/park-lane-by-cmp-no-68-gongyi-road-west-district 、 https://www.tca.gov.tw/eng/index.php?code=list&ids=327
- 地圖底圖：© OpenStreetMap contributors，https://www.openstreetmap.org/copyright 。Plotly MapLibre Scattermap 說明：https://plotly.com/python/tile-map-layers/

### V2 自我測試

```bash
python test_locations.py
python test_backend.py
```

位置比對、輸入驗證、地圖圖表資料產生及原本 C++ 整合測試均已通過。此執行環境未安裝 Streamlit，因此尚未實際開啟瀏覽器檢查卡片渲染及線上底圖；部署後請確認。原本 DFS 五秒搜尋限制、Greedy 比較、時間軸、表格及匯出功能保持不變。
