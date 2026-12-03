@echo off
chcp 65001 >nul
title NXT Desk - Cài bộ đọc CPU và FPS
echo Cài MSI Afterburner và RTSS bằng Windows Package Manager.
echo Giữ nguyên lựa chọn cài RivaTuner Statistics Server trong trình cài Afterburner nếu có.
where winget >nul 2>nul
if errorlevel 1 goto manual
winget install --exact --id Guru3D.Afterburner --source winget
winget install --exact --id Guru3D.RTSS --source winget
echo.
echo Sau khi cài, mở cả Afterburner và RTSS. Trong Afterburner bật CPU temperature và CPU clock ở Monitoring.
echo Mở NXT Desk - CPU / FPS game để xem trạng thái nguồn dữ liệu.
pause
exit /b
:manual
echo Máy chưa có winget. Mở trang chính thức để tải hai bộ cài:
start "" "https://www.msi.com/Landing/afterburner/graphics-cards"
start "" "https://www.guru3d.com/download/rtss-rivatuner-statistics-server-download/"
pause
