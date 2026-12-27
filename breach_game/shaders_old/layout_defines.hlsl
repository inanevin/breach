// -------------------------------------------------------------------------------------------------------------------------------------------------------------------------
//  This file is a part of: Breach Engine
//  https://github.com/inanevin/breach
//  
//  Author: Inan Evin
//  http://www.inanevin.com
//  
//  Copyright (c) [2025-] [Inan Evin]
//  
//  Breach is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation, version 3 of the License.
//
//  Breach is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with Breach. If not, see <https://www.gnu.org/licenses/>.
//
//  As an additional permission under section 7 of GPLv3, the copyright
//  holders grant the Breach Game Linking Exception, version 1.0,
//  in GAME-LINKING-EXCEPTION.md.
// -------------------------------------------------------------------------------------------------------------------------------------------------------------------------

#define global_cbv register(b0, space0)
#define constants_cbv register(b1, space0)

#define static_sampler_anisotropic register(s0, space0)
#define static_sampler_anisotropic_repeat register(s1, space0)
#define static_sampler_linear register(s2, space0)
#define static_sampler_linear_repeat register(s3, space0)
#define static_sampler_nearest register(s4, space0)
#define static_sampler_nearest_repeat register(s5, space0)

#define static_sampler_gui_default register(s6, space0)
#define static_sampler_gui_text register(s7, space0)
#define static_sampler_shadow_2d register(s8, space0)
#define static_sampler_shadow_cube register(s9, space0)

cbuffer brc_globals : register(b0, space0)
{
    float brc_global_delta;
    float brc_global_elapsed;
}

cbuffer brc_constants : register(b1, space0)
{
    uint brc_rp_constant0;
    uint brc_rp_constant1;
    uint brc_rp_constant2;
    uint brc_rp_constant3;
    uint brc_rp_constant4;
    uint brc_rp_constant5;
    uint brc_rp_constant6;
    uint brc_rp_constant7;
    uint brc_rp_constant8;
    uint brc_rp_constant9;
    uint brc_rp_constant10;
    uint brc_rp_constant11;
    uint brc_rp_constant12;
    uint brc_mat_constant0;
    uint brc_mat_constant1;
    uint brc_mat_constant2;
    uint brc_mat_constant3;
    uint brc_mat_constant4;
    uint brc_mat_constant5;
    uint brc_object_constant0;
    uint brc_object_constant1;
    uint brc_object_constant2;
    uint brc_object_constant3;
    uint brc_object_constant4;
    uint brc_object_constant5;
    uint brc_object_constant6;
    uint brc_object_constant7;
    uint brc_object_constant8;
    uint brc_object_constant9;
    uint brc_object_constant10;
    uint brc_object_constant11;
    uint brc_object_constant12;
}


template<typename T>
ConstantBuffer<T> brc_get_cbv(uint index)
{
    ConstantBuffer<T> b = ResourceDescriptorHeap[index];
    return b;
}

template<typename T>
StructuredBuffer<T> brc_get_ssbo(uint index)
{
    StructuredBuffer<T> b = ResourceDescriptorHeap[index];
    return b;
}

template<typename T>
RWStructuredBuffer<T> brc_get_rws_buffer(uint index)
{
    RWStructuredBuffer<T> b = ResourceDescriptorHeap[index];
    return b;
}

RWByteAddressBuffer brc_get_rwb_buffer(uint index)
{
    RWByteAddressBuffer b = ResourceDescriptorHeap[index];
    return b;
}

template<typename T>
T brc_get_texture(uint index)
{
    T txt = ResourceDescriptorHeap[index];
    return txt;
}

SamplerState brc_get_sampler_state(uint index)
{
    SamplerState ss = SamplerDescriptorHeap[index];
    return ss;
}

