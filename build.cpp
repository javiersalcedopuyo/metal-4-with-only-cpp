#include <filesystem>
#define ENABLE_LOGS

#define INCLUDE_AS_HEADER
#include "dedalo.cpp"
#undef INCLUDE_AS_HEADER


static bool compile_shaders();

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
        .post_build_scripts =
        {
            { compile_shaders, .name = "Compile shaders" }
        },
    });
}


static bool compile_shaders()
{
    static const Path src_path{ "./src/shaders/" }; 
    static const Path out_path{ "./build/bin/shaders/" }; 

    assert( FS::exists( src_path.string() + "triangle.metal" ) );
    FS::create_directory( out_path );

    i32 res = 0;

    // Compile
    res = system( "xcrun metal -c ./src/shaders/triangle.metal -o ./build/bin/shaders/triangle.air" );
    assert( res == 0 );
    // Link
    res = system( "xcrun metal -o ./build/bin/shaders/shaders.metallib ./build/bin/shaders/triangle.air " );

    return res == 0;
}
