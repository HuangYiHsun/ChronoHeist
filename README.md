# Chrono Heist

清大 I2P II 期末專案 · 鄭善澤、黃翊熏

## Demo Account

- Username: `demo`
- Password: `ChronoDemo2026`

This account contains preconfigured campaign progress, allowing all chapters, hidden sectors, endings and Archive content to be accessed for demonstration.

New accounts follow normal game progression.

在 Archive → Timeline 選取 Demo-A 至 Demo-D，按 Switch Timeline 確認，再進入 9-3 通關觀看對應結局。預設為 Demo-A。請勿在公開展示帳號填入私人資料。

## Windows x64 建置

安裝 [CMake for Windows](https://cmake.org/download/) 3.28 以上並加入 PATH，以及 [MSYS2](https://www.msys2.org/)（預設 C:\msys64）。在 MSYS2 UCRT64 終端執行

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-make mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-allegro
```

使用 C++17、MinGW Make、objdump、pkgconf 及 Allegro 5（image、font、ttf、primitives、audio、acodec）。請在解壓後含 CMakeLists.txt 的根目錄開啟新的 PowerShell，依序執行

```powershell
$env:Path = "C:\msys64\ucrt64\bin;" + $env:Path
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build -j 4
.\build\bin\ChronoHeist.exe
```

若 MSYS2 安裝位置不同，請調整第一行。預設建置會自動部署 DLL 與資產。VS Code C/C++ 可指定 `build/compile_commands.json` 作為 IntelliSense 編譯資料庫。

請完整解壓到可寫入的本機資料夾，保留 exe、DLL 與 assets 的相對位置。進度存於本機，請勿用更新檔覆蓋 save 資料夾。

## 操作

WASD 移動，E 互動，R 回溯，F 檢視機關或出口。檢視中按 Space 凍結或恢復，F 或 Esc 關閉。P 或 Esc 暫停，讀取時按 Esc 取消。對話按 Space 或滑鼠左鍵推進。

使用 OpenAI Codex 協助開發、測試，音效、環境音採原創合成。配樂音色採樣使用 [VSCO 2 CE](https://github.com/sgossner/VSCO-2-CE/tree/440300901dfe9275fd84e0b7763af1f8443ae62e)。字型授權見 `assets/fonts/LICENSE-*.txt`。 本包未附 DLL，重新散布編譯成果時請附上實際相依程式庫的授權資訊。
