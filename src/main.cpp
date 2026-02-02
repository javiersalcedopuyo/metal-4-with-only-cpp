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

static constexpr u32 WIN_WIDTH                  = 800;
static constexpr u32 WIN_HEIGHT                 = 600;
static constexpr u8  MAX_FRAMES_IN_FLIGHT       = 3;
static constexpr u8  VERTEX_BUFFER_BINDING_IDX  = 0;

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
    vec4 position;
    vec4 color;
};


// Imagine this comes from a model file...
static constexpr Array< Vertex, 3 > triangle_vertices
{
    Vertex{ .position = {  0.0,  0.5, 0.0, 1.0 }, .color = { 1, 0 ,0, 1 } },
    Vertex{ .position = {  0.5, -0.5, 0.0, 1.0 }, .color = { 0, 1, 0, 1 } },
    Vertex{ .position = { -0.5, -0.5, 0.0, 1.0 }, .color = { 0, 0, 1, 1 } }
};


struct Renderer
{
    GLFWwindow*          window     = nullptr;

    MTL::Device*         device      = nullptr;
    CA::MetalLayer*      metal_layer = nullptr;

    MTL4::CommandQueue*  cmd_queue  = nullptr;
    MTL4::CommandBuffer* cmd_buf    = nullptr;
    Array< MTL4::CommandAllocator*, MAX_FRAMES_IN_FLIGHT > cmd_allocators;

    MTL::RenderPipelineState* pso = nullptr;

    MTL::Library*        shader_lib = nullptr;

    MTL4::ArgumentTable* arg_table  = nullptr;
    MTL::ResidencySet*   residency_set = nullptr;

    MTL::SharedEvent*    frame_available_shared_event = nullptr;
    usize                frame_num                    = 0;

    Array< MTL::Buffer*, MAX_FRAMES_IN_FLIGHT > vertex_buffers;


    inline void init()
    {
        MTL::Device* device = MTL::CreateSystemDefaultDevice();
        assert( device->supportsFamily( MTL::GPUFamilyMetal4 ) );

        metal_layer = CA::MetalLayer::layer();
        metal_layer->setDevice( device );
        metal_layer->setPixelFormat( PIXEL_FORMAT );
        metal_layer->setMaximumDrawableCount( MAX_FRAMES_IN_FLIGHT );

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
            desc->setMaxBufferBindCount( 1 );

            arg_table = device->newArgumentTable( desc, /* error */ nullptr );
        }

        // Create the residency set
        {
            auto* desc = MTL::ResidencySetDescriptor::alloc();
            defer( desc->release() );

            residency_set = device->newResidencySet( desc, nullptr );
        }

        // Create the vertex buffers and add them to the residency set and the argument table
        for( u8 i = 0; i < vertex_buffers.size(); ++i )
        {
            vertex_buffers[i] = device->newBuffer(
                /* length  */ sizeof( Vertex ) * triangle_vertices.size(),
                /* options */ MTL::ResourceStorageModeShared );

            const String name = fmt( "Vertex Buffer #{}", i );
            vertex_buffers[i]->setLabel( ns_str( name.c_str() )  );

            // Because these vertex buffers are permanent for now, we can populate them, and add them
            // to the residency set and argument table here just once.
            memcpy(
                vertex_buffers[i]->contents(),
                triangle_vertices.data(),
                sizeof( Vertex ) * triangle_vertices.size() );

            residency_set->addAllocation( vertex_buffers[i] );
            arg_table->setAddress( vertex_buffers[i]->gpuAddress(), VERTEX_BUFFER_BINDING_IDX );
        }

        residency_set->commit();
        // We only have 1 command buffer so we could just add it there too
        cmd_queue->addResidencySet( residency_set );
        cmd_queue->addResidencySet( metal_layer->residencySet() );

        // Load the shader library
        shader_lib = device->newLibrary( ns_str( "build/bin/shaders/shaders.metallib" ), nullptr );

        // Create the shader function descriptors
        auto* vertex_fun_desc = MTL4::LibraryFunctionDescriptor::alloc()->init();
        defer( vertex_fun_desc->release() );
        vertex_fun_desc->setLibrary( shader_lib );
        vertex_fun_desc->setName( ns_str( "vertex_shader" ) );

        auto* fragment_fun_desc = MTL4::LibraryFunctionDescriptor::alloc()->init();
        defer( fragment_fun_desc->release() );
        fragment_fun_desc->setLibrary( shader_lib );
        fragment_fun_desc->setName( ns_str( "fragment_shader" ) );

        MTL4::Compiler* compiler;
        {
            auto* compiler_desc = MTL4::CompilerDescriptor::alloc()->init();
            defer( compiler_desc->release() );

            compiler = device->newCompiler( compiler_desc, nullptr );
        }

        // Create the PSO
        {
            auto* desc = MTL4::RenderPipelineDescriptor::alloc()->init();
            defer( desc->release() );
            desc->setLabel( ns_str( "Hello Triangle PSO" ) );
            desc->colorAttachments()->object( 0 )->setPixelFormat( PIXEL_FORMAT );
            desc->setVertexFunctionDescriptor( vertex_fun_desc );
            desc->setFragmentFunctionDescriptor( fragment_fun_desc );

            pso = compiler->newRenderPipelineState( desc, (MTL4::CompilerTaskOptions*)nullptr, (NS::Error**)nullptr );
        }

        frame_num = 0;
        frame_available_shared_event = device->newSharedEvent();
        frame_available_shared_event->setSignaledValue( 0 );
    }


    inline void destroy()
    {
        // I'll let the OS clean up the Metal objects
        glfwDestroyWindow( window );
        glfwTerminate();
    }


    inline void wait_for_available_frame()
    {
        // Don't wait for the first frames because we know for sure there'll be an available frame
        if( frame_num <= MAX_FRAMES_IN_FLIGHT )
            return;

        static constexpr u64 timeout_in_ms = 33;

        // NOTE: Intentionally ignoring the potential timeout
        frame_available_shared_event->waitUntilSignaledValue(
            frame_num - MAX_FRAMES_IN_FLIGHT,
            timeout_in_ms );
    }


    inline void render_frame()
    {
        defer( frame_num++ );

        wait_for_available_frame();
        // Signal when the GPU finishes rendering this frame
        defer( cmd_queue->signalEvent( frame_available_shared_event, frame_num ) );

        const usize frame_idx = frame_num % MAX_FRAMES_IN_FLIGHT;

        MTL4::CommandAllocator* cmd_alloc = cmd_allocators.at( frame_idx );
        cmd_alloc->reset();

        CA::MetalDrawable* surface = metal_layer->nextDrawable();
        defer( surface->present() );

        // Encode commands
        {
            cmd_buf->beginCommandBuffer( cmd_alloc );
            defer( cmd_buf->endCommandBuffer(); );

            cmd_buf->setLabel( ns_str( fmt( " {}", frame_num ) ) );

            // Render pass 1
            {
                auto* pass_desc = MTL4::RenderPassDescriptor::alloc()->init();
                defer( pass_desc->release() );

                MTL::RenderPassColorAttachmentDescriptor* color_attachment = pass_desc->colorAttachments()->object( 0 );
                color_attachment->setTexture( surface->texture() );
                color_attachment->setClearColor( MTL::ClearColor::Make(0.1, 0.1 , 0.1, 1.0 ) );
                color_attachment->setLoadAction( MTL::LoadActionClear );
                color_attachment->setStoreAction( MTL::StoreActionStore );

                MTL4::RenderCommandEncoder* encoder = cmd_buf->renderCommandEncoder( pass_desc );
                defer( encoder->endEncoding() );
                encoder->setLabel( ns_str( "Triangle" ) );
                encoder->setRenderPipelineState( pso );
                encoder->setArgumentTable( arg_table, MTL::RenderStageVertex );
                encoder->drawPrimitives( MTL::PrimitiveTypeTriangle, 0, 3 );
            }
        }

        cmd_queue->wait( surface );
        cmd_queue->commit( &cmd_buf, 1 );
        cmd_queue->signalDrawable( surface );
    }
};


int main( int argc, char* argv[] )
{
    Renderer renderer;
    renderer.init();
    defer( renderer.destroy() );

    while( !glfwWindowShouldClose( renderer.window ) )
    {
        renderer.render_frame();
        glfwPollEvents();
        // ...
    }
}
