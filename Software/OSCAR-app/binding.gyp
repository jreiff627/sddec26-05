{
  "targets": [
    {
      "target_name": "serial_addon",
      "sources": [ 
        # "./Communication/USBCommunication.c",
        # "C:/Users/catwo/dev/libs/libserialport/serialport.c",
        # "C:/Users/catwo/dev/libs/libserialport/windows.c",
        # "C:/Users/catwo/dev/libs/libserialport/timing.c"
      ],
      "include_dirs": [
        # "C:/Users/catwo/dev/libs/libserialport"
      ],
      "libraries": [
        "-lsetupapi.lib",
        "-lcfgmgr32.lib"
      ],
      "defines": [
        "LIBSERIALPORT_MSBUILD",
        "WIN32",
        "_WINDOWS"
      ],
      "msvs_settings": {
        "VCCLCompilerTool": {
          "ExceptionHandling": 1,
          "AdditionalOptions": [ "/wd4068" ] 
        }
      }
    }
  ]
}

# node-gyp configure
# node-gyp build
