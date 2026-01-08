#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3native.h>

#define MTL_PRIVATE_IMPLEMENTATION
#define NS_PRIVATE_IMPLEMENTATION
#include "Metal/Metal.hpp"

#define CA_PRIVATE_IMPLEMENTATION
#include "QuartzCore/QuartzCore.hpp"

#include "AppKit/AppKit.hpp"

#include "utils.hpp"

static constexpr u32 WIN_WIDTH            = 800;
static constexpr u32 WIN_HEIGHT           = 600;
static constexpr u8  MAX_FRAMES_IN_FLIGHT = 3;

static constexpr MTL::PixelFormat PIXEL_FORMAT = MTL::PixelFormatBGRA8Unorm_sRGB;


static GLFWwindow* init_window( CA::MetalLayer* metal_layer )
{
    glfwInit();

    glfwWindowHint( GLFW_CLIENT_API, GLFW_NO_API ); // Because GLFW wasn't designed to work with Metal
    GLFWwindow* glfw_window = glfwCreateWindow( WIN_WIDTH, WIN_HEIGHT, "Metal Only C++", nullptr, nullptr );

    auto* metal_window = reinterpret_cast< NS::Window* >( glfwGetCocoaWindow( glfw_window ) );
    NS::View* view = metal_window->contentView();
    view->setLayer( metal_layer );
    view->setWantsLayer( true );

    return glfw_window;
}


struct Vertex
{
    vec2 position;
    vec4 color;
};


struct Renderer
{
    GLFWwindow*          window     = nullptr;

    MTL::Device*         device     = nullptr;

    MTL4::CommandQueue*  cmd_queue  = nullptr;
    MTL4::CommandBuffer* cmd_buf    = nullptr;
    Array< MTL4::CommandAllocator*, MAX_FRAMES_IN_FLIGHT > cmd_allocators;

    MTL::Library*        shader_lib = nullptr;

    MTL4::ArgumentTable* arg_table  = nullptr;
    MTL::ResidencySet*   residency_set = nullptr;

    Array< MTL::Buffer*, MAX_FRAMES_IN_FLIGHT > vertex_buffers;


    inline void init()
    {
        MTL::Device* device = MTL::CreateSystemDefaultDevice();
        assert( device->supportsFamily( MTL::GPUFamilyMetal4 ) );

        CA::MetalLayer* metal_layer = CA::MetalLayer::layer();
        {
            metal_layer->setDevice( device );
            metal_layer->setPixelFormat( PIXEL_FORMAT );
            metal_layer->setMaximumDrawableCount( MAX_FRAMES_IN_FLIGHT );
        }

        window = init_window( metal_layer );

        cmd_queue = device->newMTL4CommandQueue();
        cmd_buf   = device->newCommandBuffer();
        for( auto& alloc: cmd_allocators )
        {
            alloc = device->newCommandAllocator();
        }

        shader_lib = device->newDefaultLibrary();

        // Create the argument table
        {
            auto* desc = MTL4::ArgumentTableDescriptor::alloc();
            defer( desc->release() );
            desc->setMaxBufferBindCount( 2 );

            arg_table = device->newArgumentTable( desc, /* error */ nullptr );
        }

        // Create the residency set
        {
            auto* desc = MTL::ResidencySetDescriptor::alloc();
            defer( desc->release() );

            residency_set = device->newResidencySet( desc, nullptr );
        }

        // Create the vertex buffers and add them to the residency set
        for( u8 i = 0; i < vertex_buffers.size(); ++i )
        {
            vertex_buffers[i] = device->newBuffer( sizeof( Vertex ) * 3, /* options */ {} );
            const String name = fmt( "Vertex Buffer #{}", i );
            vertex_buffers[i]->setLabel( ns_str( name.c_str() )  );

            residency_set->addAllocation( vertex_buffers[i] );
        }

        residency_set->commit();
        // We only have 1 command buffer so we could just add it there too
        cmd_queue->addResidencySet( residency_set );
    }


    inline void destroy()
    {
        // I'll let the OS clean up the Metal objects
        glfwDestroyWindow( window );
        glfwTerminate();
    }
};


int main( int argc, char* argv[] )
{
    Renderer renderer;
    renderer.init();
    defer( renderer.destroy() );

    while( !glfwWindowShouldClose( renderer.window ) )
    {
        glfwPollEvents();
        // ...
    }
}
