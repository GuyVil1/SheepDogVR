# Keep the changes local to the pinned VR dependency. Ordinary SDL textures
# retain their usage-derived default state.
set(sdw_sdl_d3d12_xr "${sdl3_SOURCE_DIR}/src/gpu/d3d12/SDL_gpu_d3d12.c")
file(READ "${sdw_sdl_d3d12_xr}" sdw_xr_original)
set(sdw_xr_source "${sdw_xr_original}")

function(sdw_patch_xr before after)
    string(FIND "${sdw_xr_source}" "${after}" already_patched)
    if(already_patched LESS 0)
        string(FIND "${sdw_xr_source}" "${before}" patch_point)
        if(patch_point LESS 0)
            message(FATAL_ERROR "Pinned SDL D3D12 OpenXR patch point missing: ${before}")
        endif()
        string(REPLACE "${before}" "${after}" sdw_xr_source "${sdw_xr_source}")
        set(sdw_xr_source "${sdw_xr_source}" PARENT_SCOPE)
    endif()
endfunction()

# The PC mirror samples the eye image. Preserve the wrapper's sampler capability.
sdw_patch_xr(
        "container->header.info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;"
        "container->header.info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;")
sdw_patch_xr([=[        textureContainers[idx] = (D3D12TextureContainer *)SDL_malloc(sizeof(D3D12TextureContainer));]=] [=[        // The XR wrapper creates RTVs above, but also needs a real SRV if
        // the application will sample this image (e.g. the desktop mirror).
        if (createInfo.usageFlags & XR_SWAPCHAIN_USAGE_SAMPLED_BIT) {
            D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc;
            SDL_zero(srvDesc);
            srvDesc.Format = SDLToD3D12_TextureFormat[format];
            srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            if (createInfo.arraySize > 1) {
                srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
                srvDesc.Texture2DArray.MipLevels = createInfo.mipCount;
                srvDesc.Texture2DArray.ArraySize = createInfo.arraySize;
            } else {
                srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
                srvDesc.Texture2D.MipLevels = createInfo.mipCount;
            }
            D3D12_INTERNAL_AssignStagingDescriptorHandle(renderer,
                D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, &texture->srvHandle);
            if (texture->srvHandle.cpuHandle.ptr) {
                ID3D12Device_CreateShaderResourceView(renderer->device, texture->resource,
                    &srvDesc, texture->srvHandle.cpuHandle);
            }
        }

        textureContainers[idx] = (D3D12TextureContainer *)SDL_malloc(sizeof(D3D12TextureContainer));]=])
sdw_patch_xr([=[    bool externallyManaged;
} D3D12TextureContainer;]=] [=[    bool externallyManaged;
    bool xrRenderTargetState;
} D3D12TextureContainer;]=])
sdw_patch_xr([=[        container->externallyManaged = true;
        container->canBeCycled = false;]=] [=[        container->externallyManaged = true;
        const char *xrStateFix = SDL_getenv("SDW_VR_XR_IMAGE_HANDOFF_FIX");
        container->xrRenderTargetState = xrStateFix && SDL_strcmp(xrStateFix, "1") == 0;
        container->canBeCycled = false;]=])
sdw_patch_xr([=[static void D3D12_INTERNAL_TextureSubresourceTransitionFromDefaultUsage(]=] [=[static D3D12_RESOURCE_STATES SDW_D3D12_TextureDefaultState(D3D12TextureContainer *container)
{
    // OpenXR hands color images to the application in RENDER_TARGET and
    // expects the same state back. SAMPLER only adds a capability.
    if (container->externallyManaged && container->xrRenderTargetState) {
        return D3D12_RESOURCE_STATE_RENDER_TARGET;
    }
    return D3D12_INTERNAL_DefaultTextureResourceState(container->header.info.usage);
}

static void D3D12_INTERNAL_TextureSubresourceTransitionFromDefaultUsage(]=])
sdw_patch_xr(
        "D3D12_INTERNAL_DefaultTextureResourceState(textureSubresource->parent->container->header.info.usage)"
        "SDW_D3D12_TextureDefaultState(textureSubresource->parent->container)")

# Regular SDL samplers assume their texture already has a shader resource state.
# Bracket the optional PC mirror read while the app still owns the XR image.
# This block was installed in the previous local build. Expand it on an
# existing dependency checkout as well as a fresh download.
set(sdw_old_sampling [=[void SDW_D3D12_SetXrImageSampling(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUTexture *texture, bool sampling)
{
    D3D12TextureContainer *container = (D3D12TextureContainer *)texture;
    if (!container->externallyManaged || !container->xrRenderTargetState) {
        return;
    }
    if (sampling) {
        D3D12_INTERNAL_TextureTransitionFromDefaultUsage((D3D12CommandBuffer *)commandBuffer,
            D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE, container->activeTexture);
    } else {
        D3D12_INTERNAL_TextureTransitionToDefaultUsage((D3D12CommandBuffer *)commandBuffer,
            D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE, container->activeTexture);
    }
}

]=])
set(sdw_sampling [=[bool SDW_D3D12_SetXrImageSampling(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUTexture *texture, bool sampling)
{
    D3D12TextureContainer *container = (D3D12TextureContainer *)texture;
    if (!container->activeTexture->srvHandle.cpuHandle.ptr) {
        return SDL_SetError("D3D12 mirror source has no shader resource view");
    }
    if (!container->externallyManaged || !container->xrRenderTargetState) {
        return true;
    }
    if (sampling) {
        D3D12_INTERNAL_TextureTransitionFromDefaultUsage((D3D12CommandBuffer *)commandBuffer,
            D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE, container->activeTexture);
    } else {
        D3D12_INTERNAL_TextureTransitionToDefaultUsage((D3D12CommandBuffer *)commandBuffer,
            D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE, container->activeTexture);
    }
    return true;
}

]=])
string(FIND "${sdw_xr_source}" "${sdw_old_sampling}" sdw_old_sampling_at)
if(NOT sdw_old_sampling_at LESS 0)
    sdw_patch_xr("${sdw_old_sampling}" "${sdw_sampling}")
else()
    set(sdw_buffer_state "static D3D12_RESOURCE_STATES D3D12_INTERNAL_DefaultBufferResourceState(")
    sdw_patch_xr("${sdw_buffer_state}" "${sdw_sampling}${sdw_buffer_state}")
endif()

if(NOT sdw_xr_original STREQUAL sdw_xr_source)
    file(WRITE "${sdw_sdl_d3d12_xr}" "${sdw_xr_source}")
endif()
