Import("env")

# PlatformIO passes -Oz to the compiler only. Apply it to the LTO link too.
env.Append(LINKFLAGS=["-Oz", "-flto-partition=one"])
