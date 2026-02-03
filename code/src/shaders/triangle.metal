#include <metal_stdlib>

using namespace metal;

static constant uint VERTEX_BUFFER_BINDING_IDX = 0;

struct VertexIn
{
    float4 position;
    float4 color;
};

struct VertexOut
{
    float4 position [[position]];
    float4 color;
};


vertex
VertexOut vertex_shader(
    uint id [[ vertex_id ]],
    constant VertexIn* vertices [[ buffer( VERTEX_BUFFER_BINDING_IDX ) ]] )
{
    return{ vertices[ id ].position, vertices[ id ].color };
}


fragment
float4 fragment_shader( const VertexOut in [[stage_in]] )
{
    return in.color;
}
