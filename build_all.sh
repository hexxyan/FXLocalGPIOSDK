#!/bin/bash
set -e

# 定义输出目录
OUTPUT_DIR="release/linux-arm"
mkdir -p $OUTPUT_DIR

echo "=== 1. Building C# Projects (Target: linux-arm, Net8.0) ==="

# 编译 C# Demo
# -r linux-arm: 指定运行时为 linux-arm
# --self-contained: 包含运行时，无需目标机器安装 .NET
# /p:PublishSingleFile=true: 生成单文件
dotnet publish examples/dotnet/ConsoleDemo.csproj \
    -c Release \
    -r linux-arm \
    --self-contained true \
    /p:PublishSingleFile=true \
    -o tmp_dotnet_build

# 将构建产物移动到输出目录
cp tmp_dotnet_build/ConsoleDemo $OUTPUT_DIR/
# 同时也拷贝 DLL (如果是依赖模式需要，单文件模式其实包含在内了，但为了 SDK 用户，我们单独编译一下 SDK DLL)
dotnet publish ./dotnet/FXLocalGPIOSDKWrapper/FXLocalGPIOSDKWrapper.csproj -c Release -r linux-arm -o ./tmp_sdk_build/

cp tmp_sdk_build/FXLocalGPIOSDKWrapper.dll $OUTPUT_DIR/

echo "=== C# Build Complete ==="

echo "=== 2. Building C Library (Target: linux-arm) ==="

if command -v docker &> /dev/null; then
    echo "Docker detected. Using Docker container for cross-compilation..."
    
    # 构建编译镜像
    docker build -t fxlocalgpio-builder -f Dockerfile.build .
    
    # 运行容器并将 .so 拷贝出来
    # 使用临时容器实例 create -> cp -> rm
    CONTAINER_ID=$(docker create fxlocalgpio-builder)
    docker cp $CONTAINER_ID:/src/build/libfxlocalgpio.so $OUTPUT_DIR/
    docker rm $CONTAINER_ID
    
    echo "C Library built successfully using Docker."
else
    echo "WARNING: Docker not found. Attempting local build with 'arm-linux-gnueabihf-gcc'..."
    
    mkdir -p build
    cd build
    cmake -DCMAKE_C_COMPILER=arm-linux-gnueabihf-gcc \
          -DCMAKE_SYSTEM_NAME=Linux \
          -DCMAKE_SYSTEM_PROCESSOR=arm \
          ..
    make
    cp libfxlocalgpio.so ../$OUTPUT_DIR/
    cd ..
fi

echo "=== Build Finished ==="
echo "Artifacts are in: $OUTPUT_DIR"
ls -l $OUTPUT_DIR
