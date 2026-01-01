
#define INCLUDE_AS_HEADER
#include "dedalo.cpp"
#undef INCLUDE_AS_HEADER

extern "C"
void build( Project* project, const MainArgvSlice args )
{
    assert( project );

    *project = Project(
    {
        .name = "metal-only-cpp",
        .dependencies =
        {
            { "glfw" }
        },
        .frameworks =
        {
            { "AppKit" }, { "Foundation" }, { "QuartzCore" }, { "Metal" }
        },
        .common_compiler_flags =
        {
            // metal-cpp needs these
            "Wno-gnu-anonymous-struct",
            "Wno-nested-anon-types"
        },
    });
}
