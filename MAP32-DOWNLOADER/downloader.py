import os
import requests
import math
from concurrent.futures import ThreadPoolExecutor, as_completed

# ==========================================
# 1. 下載設定 (涵蓋台灣範圍)
# ==========================================
LAT_MAX = 25.4  
LAT_MIN = 21.8  
LON_MIN = 120.0 
LON_MAX = 122.0 

ZOOM_MIN = 9
ZOOM_MAX = 14  # 🌟 已升級至 14 層級

OUTPUT_DIR = "maps/raster_tiles"
TILE_SERVER_URL = "https://a.basemaps.cartocdn.com/dark_all/{z}/{x}/{y}.png"
MAX_THREADS = 15 # 🌟 線程數，可依網路速度調整

# ==========================================
# 2. 座標轉換公式
# ==========================================
def deg2num(lat_deg, lon_deg, zoom):
    lat_rad = math.radians(lat_deg)
    n = 2.0 ** zoom
    xtile = int((lon_deg + 180.0) / 360.0 * n)
    ytile = int((1.0 - math.asinh(math.tan(lat_rad)) / math.pi) / 2.0 * n)
    return (xtile, ytile)

def download_single_tile(z, x, y):
    folder_path = os.path.join(OUTPUT_DIR, str(z), str(x))
    os.makedirs(folder_path, exist_ok=True)
    file_path = os.path.join(folder_path, f"{y}.png")
    
    if os.path.exists(file_path):
        return True

    url = TILE_SERVER_URL.format(z=z, x=x, y=y)
    try:
        response = requests.get(url, timeout=10)
        if response.status_code == 200:
            with open(file_path, "wb") as f:
                f.write(response.content)
            return True
    except:
        pass
    return False

# ==========================================
# 3. 執行下載
# ==========================================
if __name__ == "__main__":
    tasks = []
    for z in range(ZOOM_MIN, ZOOM_MAX + 1):
        x_min, y_max = deg2num(LAT_MIN, LON_MIN, z)
        x_max, y_min = deg2num(LAT_MAX, LON_MAX, z)
        for x in range(x_min, x_max + 1):
            for y in range(y_min, y_max + 1):
                tasks.append((z, x, y))

    print(f"🚀 啟動多線程下載！預計下載/檢查 {len(tasks)} 張圖磚...")
    
    with ThreadPoolExecutor(max_workers=MAX_THREADS) as executor:
        future_to_tile = {executor.submit(download_single_tile, z, x, y): (z, x, y) for z, x, y in tasks}
        count = 0
        for future in as_completed(future_to_tile):
            count += 1
            if count % 100 == 0:
                print(f"⏳ 已處理: {count}/{len(tasks)}")

    print("🎉 下載完成！請將 maps 資料夾複製到 SD 卡。")