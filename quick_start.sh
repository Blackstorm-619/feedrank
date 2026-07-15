#!/bin/bash
set -e

echo "======================================"
echo "FeedRank Quick Start Setup"
echo "======================================"
echo ""

# Check prerequisites
echo "📋 Checking prerequisites..."
MISSING_DEPS=0

command -v cmake &> /dev/null || { echo "  ❌ CMake not found"; MISSING_DEPS=1; }
command -v g++ &> /dev/null || { echo "  ❌ G++ not found"; MISSING_DEPS=1; }
command -v sqlite3 &> /dev/null || { echo "  ❌ SQLite3 not found"; MISSING_DEPS=1; }

if [ $MISSING_DEPS -eq 1 ]; then
    echo ""
    echo "Install missing dependencies:"
    echo "  sudo apt-get update"
    echo "  sudo apt-get install -y cmake g++ sqlite3 libsqlite3-dev libboost-all-dev"
    exit 1
fi

echo "  ✓ CMake found"
echo "  ✓ G++ found"
echo "  ✓ SQLite3 found"
echo ""

# Download Crow and nlohmann/json
echo "📥 Downloading dependencies..."

mkdir -p /tmp/crow_deps
cd /tmp/crow_deps

echo "  - Downloading Crow header..."
wget -q https://github.com/CrowCpp/Crow/releases/download/v1.0%2B5/crow_all.h
sudo cp crow_all.h /usr/local/include/ 2>/dev/null || cp crow_all.h /usr/local/include/

echo "  - Downloading nlohmann/json..."
mkdir -p json_tmp/nlohmann
wget -q https://github.com/nlohmann/json/releases/download/v3.11.2/json.hpp
sudo cp json.hpp /usr/local/include/nlohmann/ 2>/dev/null || cp json.hpp /usr/local/include/nlohmann/

cd - > /dev/null
echo "  ✓ Dependencies downloaded"
echo ""

# Build project
PROJECT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
cd "$PROJECT_DIR"

echo "🔨 Building FeedRank..."
rm -rf build
mkdir -p build
cd build
cmake .. > /dev/null 2>&1
make > /dev/null 2>&1

if [ ! -f feedrank ]; then
    echo "  ❌ Build failed"
    exit 1
fi

echo "  ✓ Build successful"
echo ""

# Verify executable
echo "✅ Setup Complete!"
echo ""
echo "Next steps:"
echo ""
echo "1. Run the server:"
echo "   cd $PROJECT_DIR"
echo "   ./build/feedrank"
echo ""
echo "2. Test the API (in another terminal):"
echo "   curl http://localhost:8080/health"
echo ""
echo "3. Or open VS Code:"
echo "   code $PROJECT_DIR"
echo ""
echo "4. For Docker deployment:"
echo "   docker build -t feedrank:latest ."
echo "   docker-compose up -d"
echo ""
