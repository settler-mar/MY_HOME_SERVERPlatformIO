"""PlatformIO pre hook: select the environment-local filesystem source."""
Import("env")

from SCons.Script import COMMAND_LINE_TARGETS

profile = env.subst("$PIOENV")
env.Append(CPPDEFINES=[("MY_HOME_RESOURCE_PROFILE", '\\"%s\\"' % profile)])
env.Replace(PROJECT_DATA_DIR=env.subst("$BUILD_DIR/resources/files"))
env.Replace(PROJECTDATA_DIR="$PROJECT_DATA_DIR")

if "uploadfs" in COMMAND_LINE_TARGETS or "uploadfsota" in COMMAND_LINE_TARGETS:
    if "nobuild" in COMMAND_LINE_TARGETS:
        print("Error: rebuild the environment resource image before full filesystem upload.")
        env.Exit(1)
    print("WARNING: Full LittleFS upload replaces all filesystem contents, including device settings.")

if {"buildfs", "uploadfs", "uploadfsota"} & set(COMMAND_LINE_TARGETS):
    # Some ESP32 platforms disable LDF for filesystem targets in their builder.
    # Resource selection still needs the actual firmware dependency graph.
    # Capture the configured mode before that optimization and restore it
    # immediately before the normal BuildProgram dependency resolution.
    original_ldf_mode = env.GetProjectOption("lib_ldf_mode")
    original_build_program = env.BuildProgram

    def build_program_for_resources(build_env):
        config = build_env.GetProjectConfig()
        config.set("env:" + profile, "lib_ldf_mode", original_ldf_mode)
        return original_build_program()

    env.AddMethod(build_program_for_resources, "BuildProgram")
