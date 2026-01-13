#!/bin/bash
# 编译 C 原生库 (libfxlocalgpio.so) - 多架构版本
# 使用 Docker 交叉编译到 linux-arm / linux-arm64 / linux-x64

set -e

echo "=== 编译 C Native Library (多架构) ==="

# 检查是否在正确目录
if [ ! -f "CMakeLists.txt" ]; then
    echo "❌ 错误: 请在 FXLocalGPIO 根目录运行此脚本"
    exit 1
fi

# 构建 Docker 镜像
echo "🐳 构建 Docker 镜像..."
docker build -t fxlocalgpio-builder -f Dockerfile.build .

# 清理函数 - 使用 Docker 删除 build 目录以避免权限问题
clean_build() {
    docker run --rm -v $(pwd):/src fxlocalgpio-builder rm -rf /src/build
}

# ========== ARM32 (RK3506) ==========
echo ""
echo "➡️ [1/3] Building for ARM32 (linux-arm)..."
clean_build
docker run --rm -v $(pwd):/src fxlocalgpio-builder /bin/bash -c \
    "mkdir -p build && cd build && cmake -DCMAKE_C_COMPILER=arm-linux-gnueabihf-gcc .. && make"
mkdir -p release/linux-arm
cp build/libfxlocalgpio.so release/linux-arm/

# ========== ARM64 (RK3576/T507) ==========
echo ""
echo "➡️ [2/3] Building for ARM64 (linux-arm64)..."
clean_build
docker run --rm -v $(pwd):/src fxlocalgpio-builder /bin/bash -c \
    "mkdir -p build && cd build && cmake -DCMAKE_C_COMPILER=aarch64-linux-gnu-gcc .. && make"
mkdir -p release/linux-arm64
cp build/libfxlocalgpio.so release/linux-arm64/

# ========== x64 (PC) ==========
echo ""
echo "➡️ [3/3] Building for x64 (linux-x64)..."
clean_build
docker run --rm -v $(pwd):/src fxlocalgpio-builder /bin/bash -c \
    "mkdir -p build && cd build && cmake .. && make"
mkdir -p release/linux-x64
cp build/libfxlocalgpio.so release/linux-x64/

# 最终清理
clean_build

echo ""
echo "✅ 全部编译完成!"
echo ""
echo "📦 输出:"
ls -lh release/linux-arm/libfxlocalgpio.so
ls -lh release/linux-arm64/libfxlocalgpio.so
ls -lh release/linux-x64/libfxlocalgpio.so
