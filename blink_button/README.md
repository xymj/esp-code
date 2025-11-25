## 1、vscode 工程c_cpp_properties.json配置

此配置能定位到具体的头文件列表，保证点击头文件正常跳转，代码提示正常

```json
{
    "configurations": [
        {
            "name": "Mac",
            "compilerPath": "${config:idf.toolsPath}/tools/xtensa-esp-elf/esp-14.2.0_20241119/xtensa-esp-elf/bin/xtensa-esp32-elf-gcc",
            "compileCommands": "${config:idf.buildPath}/compile_commands.json",
            "includePath": [
                "${workspaceFolder}/**",
                "${workspaceFolder}/build/config",
                "${workspaceFolder}/managed_components/espressif__led_strip/include",
                 "${config:idf.espIdfPath}/components/**",
                 "${config:idf.espIdfPathWin}/components/**",
                 "${config:idf.espIdfPathWin}/components/**",

            ],
             "browse": {
                "path": [
                    "${config:idf.espIdfPath}/components",
                    "${config:idf.espIdfPathWin}/components",
                    "${workspaceFolder}"
                ],
                "limitSymbolsToIncludedHeaders": true
            },
        }
    ],
    "version": 4
}
```

## 2、添加自定义组件命令

* 使用命令：`idf.py -C components create-component led_blink`

## 3、引用外部组件依赖

* 输入命令添加依赖 `idf.py add-dependency "espressif/button^3.2.0"`

## 4、选择esp开发板

* 主控型号为ESP32-WROOM-32
* USB转串口芯片：USB转串口芯片为CH340的开发板，容易找不到驱动，推荐使用**USB转串口芯片型号为CP210x**的开发板
