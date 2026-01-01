#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#define GFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3native.h>

#define MTL_PRIVATE_IMPLEMENTATION
#define NS_PRIVATE_IMPLEMENTATION
#include "Metal/Metal.hpp"

#define CA_PRIVATE_IMPLEMENTATION
#include "QuartzCore/QuartzCore.hpp"

#include "utils.hpp"

static constexpr u32 WIN_WIDTH            = 800;
static constexpr u32 WIN_HEIGHT           = 600;
static constexpr u8  MAX_FRAMES_IN_FLIGHT = 3;

static constexpr MTL::PixelFormat PIXEL_FORMAT = MTL::PixelFormatBGRA8Unorm_sRGB;

static inline void print_metal_version( MTL::Device* device )
{
    if( device->supportsFamily( MTL::GPUFamilyMetal4 ) )
    {
        printf( "Using Metal 4\n" );
    }
    else if( device->supportsFamily( MTL::GPUFamilyMetal3 ) )
    {
        printf( "Using Metal 3\n" );
    }
    else {
        printf( "Using Metal 2\n" ); // ???
    }
}


int main( int argc, char* argv[] )
{
    MTL::Device* device = MTL::CreateSystemDefaultDevice();
    print_metal_version( device );

    CA::MetalLayer* metal_layer = CA::MetalLayer::layer();
    {
        metal_layer->setDevice( device );
        metal_layer->setPixelFormat( PIXEL_FORMAT );
        metal_layer->setMaximumDrawableCount( MAX_FRAMES_IN_FLIGHT );
    }

    glfwInit();
    defer( glfwTerminate() );

    GLFWwindow* glfw_window = glfwCreateWindow( WIN_WIDTH, WIN_HEIGHT, "Metal Only C++", nullptr, nullptr );
    defer( glfwDestroyWindow( glfw_window ) );

    while( !glfwWindowShouldClose( glfw_window ) )
    {
        glfwPollEvents();
        // ...
    }
}
