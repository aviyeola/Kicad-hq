set "KICAD_RUN_FROM_BUILD_DIR=1"
set "KICAD_USE_EXTERNAL_PYTHONHOME=1"
set "PYTHONHOME=G:/CodeBranch/kicad/kicad_master/kicad-hq-source/build/Debug/vcpkg_installed/x64-windows/tools/python3"
set "PYTHONPATH=G:/CodeBranch/kicad/kicad_master/kicad-hq-source/build/Debug/pcbnew;D:/CodeBranch/kicad_master/kicad-source/pcbnew/python"
set "path=G:/CodeBranch/kicad/kicad_master/kicad-hq-source/build/Debug/vcpkg_installed/x64-windows/debug/bin"
set "VCPKG_ROOT=G:/CodeBranch/kicad/kicad_master/vcpkg/vcpkg"
@echo off

REM 创建目标目录
mkdir build\Debug\kicad

REM 搜索并拷贝文件
for /R build %%A in (*.dll) do (
  REM echo 复制文件: %%A
  copy "%%A" .\build\Debug\kicad\
)

REM 将 build\Debug\vcpkg_installed\x64-windows\tools\python3 下所有文件及文件夹拷贝至 build/kicad
copy .\build\Debug\vcpkg_installed\x64-windows\tools\python3\*.* .\build\Debug\kicad

echo 完成拷贝

REM 拷贝图片文件
mkdir .\build\Debug\share\kicad\resources
copy .\build\Debug\resources\images.tar.gz .\build\Debug\share\kicad\resources\images.tar.gz

REM 拷贝PCM插件json文件
mkdir .\build\Debug\share\kicad\schemas
copy .\build\Debug\schemas\pcm.v1.schema.json .\build\Debug\share\kicad\schemas\pcm.v1.schema.json
REM ## %~dp0kicad.sln
pause