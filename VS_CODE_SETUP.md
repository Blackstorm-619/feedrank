# VS Code Setup for FeedRank Development

## Step 1: Open the Project

1. Open VS Code
2. File → Open Folder → Select `~/feedrank`
3. VS Code will detect the CMake project automatically

## Step 2: Install Essential Extensions

In VS Code, press `Ctrl+Shift+X` (Extensions) and install:

1. **C/C++** (by Microsoft)
   - Provides IntelliSense, debugging, code navigation
   
2. **CMake** (by twxs)
   - CMake language support and project configuration
   
3. **CMake Tools** (by Microsoft)
   - Build integration with VS Code
   
4. **Clang-Format** (optional, for code formatting)
   - Keeps code style consistent

5. **SQLite** (by alexcvzz)
   - View and query SQLite databases inline

## Step 3: Configure IntelliSense

Create `.vscode/c_cpp_properties.json`:

```json
{
    "configurations": [
        {
            "name": "Linux",
            "includePath": [
                "${workspaceFolder}/include",
                "${workspaceFolder}/src",
                "/usr/local/include",
                "/usr/include"
            ],
            "defines": [],
            "compilerPath": "/usr/bin/g++",
            "cStandard": "c11",
            "cppStandard": "c++17",
            "intelliSenseMode": "linux-gcc-x64"
        }
    ],
    "version": 4
}
```

## Step 4: Configure CMake

Create `.vscode/settings.json`:

```json
{
    "cmake.configureOnOpen": true,
    "cmake.buildDirectory": "${workspaceFolder}/build",
    "C_Cpp.default.configurationProvider": "ms-vscode.cmake-tools",
    "editor.formatOnSave": true,
    "[cpp]": {
        "editor.defaultFormatter": "xaver.clang-format",
        "editor.formatOnSave": true
    }
}
```

## Step 5: Build & Debug Configuration

Create `.vscode/launch.json` for debugging:

```json
{
    "version": "0.2.0",
    "configurations": [
        {
            "name": "Debug FeedRank",
            "type": "cppdbg",
            "request": "launch",
            "program": "${workspaceFolder}/build/feedrank",
            "args": [],
            "stopAtEntry": false,
            "cwd": "${workspaceFolder}",
            "environment": [],
            "externalConsole": true,
            "MIMode": "gdb",
            "setupCommands": [
                {
                    "description": "Enable pretty-printing for gdb",
                    "text": "-enable-pretty-printing",
                    "ignoreFailures": true
                }
            ],
            "preLaunchTask": "build",
            "miDebuggerPath": "/usr/bin/gdb"
        }
    ]
}
```

Create `.vscode/tasks.json` for build tasks:

```json
{
    "version": "2.0.0",
    "tasks": [
        {
            "label": "build",
            "type": "shell",
            "command": "bash",
            "args": [
                "-c",
                "cd ${workspaceFolder}/build && cmake .. && make"
            ],
            "group": {
                "kind": "build",
                "isDefault": true
            },
            "problemMatcher": "$gcc"
        },
        {
            "label": "clean",
            "type": "shell",
            "command": "bash",
            "args": [
                "-c",
                "rm -rf ${workspaceFolder}/build && mkdir ${workspaceFolder}/build"
            ]
        },
        {
            "label": "run",
            "type": "shell",
            "command": "${workspaceFolder}/build/feedrank",
            "dependsOn": "build",
            "group": {
                "kind": "test",
                "isDefault": true
            }
        }
    ]
}
```

## Step 6: Build the Project

1. Press `Ctrl+Shift+B` to trigger the default build task
2. Or use the CMake extension:
   - Click "CMake" in the bottom status bar
   - Select "Configure" then "Build"
3. Output will appear in the "Terminal" tab

## Step 7: Run & Debug

**Run the server:**
```bash
# Press Ctrl+Shift+` to open terminal
./build/feedrank
# Server starts on http://localhost:8080
```

**Debug:**
1. Set breakpoints by clicking on line numbers (red dots)
2. Press `F5` or Debug → Start Debugging
3. Use Debug Console to inspect variables, step through code

## Step 8: Testing Endpoints

Use the REST Client extension (optional):

1. Install **REST Client** by Huachao Mao
2. Create `requests.http` in root:

```http
### Create User
POST http://localhost:8080/users
Content-Type: application/json

{
  "username": "alice"
}

### Get Feed
GET http://localhost:8080/feed?limit=10

### Create Post
POST http://localhost:8080/posts
Content-Type: application/json

{
  "user_id": 1,
  "content": "Hello FeedRank!"
}

### Like Post
POST http://localhost:8080/posts/1/like
Content-Type: application/json

{
  "user_id": 2
}
```

3. Click "Send Request" above each request to test

## Step 9: Version Control (Git)

Initialize Git:
```bash
cd ~/feedrank
git init
git add .
git commit -m "Initial FeedRank project structure"
git remote add origin https://github.com/yourusername/feedrank.git
git push -u origin main
```

## Keyboard Shortcuts (Quick Reference)

| Action | Shortcut |
|--------|----------|
| Build | `Ctrl+Shift+B` |
| Debug | `F5` |
| Step Over | `F10` |
| Step Into | `F11` |
| Continue | `F5` |
| Stop | `Shift+F5` |
| Terminal | `Ctrl+`` |
| Go to Definition | `F12` |
| Find Usages | `Shift+F12` |
| Quick Fix | `Ctrl+.` |
| Format | `Shift+Alt+F` |

## Troubleshooting

### IntelliSense not working
- Command Palette (`Ctrl+Shift+P`) → "C/C++: Rescan Solutions"
- Restart VS Code

### Build fails
- Delete `build/` folder
- Run `cmake ..` manually in build/
- Check output for missing dependencies

### Header files not found
- Verify paths in `.vscode/c_cpp_properties.json`
- Ensure Crow and nlohmann/json headers are installed:
  ```bash
  wget https://github.com/CrowCpp/Crow/releases/download/v1.0%2B5/crow_all.h -O /usr/local/include/crow_all.h
  wget https://github.com/nlohmann/json/releases/download/v3.11.2/json.hpp -O /usr/local/include/nlohmann/json.hpp
  ```

## Next: Code Navigation Tips

- **Ctrl+P** → Search files
- **Ctrl+F** → Search in file
- **Ctrl+H** → Find & Replace
- **Alt+O** → Toggle between .h and .cpp

Happy coding! 🚀
