/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

#include "tr_local.h"
#include <utility>
#include "vk_runtime_profile.h"

// Keep the depth image detached while sampling it, then restore both
// aspects for the post-bloom render pass.
static void vk_ao_depth_transition(bool sampling) {
	VkImageMemoryBarrier barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	barrier.image = vk.depth_image;
	barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.subresourceRange = { VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1 };
	if (glConfig.stencilBits) barrier.subresourceRange.aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
	const VkPipelineStageFlags tests = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	const VkAccessFlags depth = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
	barrier.srcAccessMask = sampling ? depth : VK_ACCESS_SHADER_READ_BIT;
	barrier.dstAccessMask = sampling ? VK_ACCESS_SHADER_READ_BIT : depth;
	barrier.oldLayout = sampling ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	barrier.newLayout = sampling ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
	qvkCmdPipelineBarrier(vk.cmd->command_buffer, sampling ? tests : VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
		sampling ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT : tests, 0, 0, NULL, 0, NULL, 1, &barrier);
}

// Copy resolved world color before HUD drawing. No read/write feedback.
static void vk_copy_scene() {
	VkImageMemoryBarrier barriers[2] = {};
	for (int i=0;i<2;++i) {
		auto &b=barriers[i];
		b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
		b.image=i ? vk.sceneCopy : vk.color_image;
		b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
		b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
		b.oldLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		b.newLayout=i ? VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
		b.srcAccessMask=i ? VK_ACCESS_SHADER_READ_BIT : VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		b.dstAccessMask=i ? VK_ACCESS_TRANSFER_WRITE_BIT : VK_ACCESS_TRANSFER_READ_BIT;
	}
	const auto stages=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
	qvkCmdPipelineBarrier(vk.cmd->command_buffer,stages,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,2,barriers);
	VkImageCopy copy={};
	copy.srcSubresource=copy.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
	copy.extent={(uint32_t)glConfig.vidWidth,(uint32_t)glConfig.vidHeight,1};
	qvkCmdCopyImage(vk.cmd->command_buffer,vk.color_image,barriers[0].newLayout,vk.sceneCopy,barriers[1].newLayout,1,&copy);
	for(auto &b:barriers) {
		b.oldLayout=b.newLayout;
		b.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		b.srcAccessMask=b.dstAccessMask;
		b.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
	}
	barriers[0].dstAccessMask|=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	qvkCmdPipelineBarrier(vk.cmd->command_buffer,VK_PIPELINE_STAGE_TRANSFER_BIT,stages,0,0,NULL,0,NULL,2,barriers);
}

// Color already has a resolved copy. Alternate its ownership after the draw,
// so that only depth needs an additional transfer. The stencil aspect must
// transition with depth on Vulkan 1.0, but its contents are never sampled.
static void vk_save_temporal_depth() {
    VkImageMemoryBarrier barriers[2]={};
    for(int i=0;i<2;++i) {
        auto &b=barriers[i];
        b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        b.image=i?vk.previousDepth:vk.depth_image;
        b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        b.subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT,0,1,0,1};
        if(glConfig.stencilBits)b.subresourceRange.aspectMask|=VK_IMAGE_ASPECT_STENCIL_BIT;
        b.oldLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        b.newLayout=i?VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        b.srcAccessMask=VK_ACCESS_SHADER_READ_BIT;
        if(!i)b.srcAccessMask|=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        b.dstAccessMask=i?VK_ACCESS_TRANSFER_WRITE_BIT:VK_ACCESS_TRANSFER_READ_BIT;
    }
    const auto stages=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
        VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    auto cmd=vk.cmd->command_buffer;
    qvkCmdPipelineBarrier(cmd,stages,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,2,barriers);
    VkImageCopy copy={};
    copy.srcSubresource=copy.dstSubresource={VK_IMAGE_ASPECT_DEPTH_BIT,0,0,1};
    copy.extent={unsigned(glConfig.vidWidth),unsigned(glConfig.vidHeight),1};
    qvkCmdCopyImage(cmd,vk.depth_image,barriers[0].newLayout,vk.previousDepth,barriers[1].newLayout,1,&copy);
    for(int i=0;i<2;++i) {
        auto &b=barriers[i];
        b.oldLayout=b.newLayout;
        b.newLayout=i?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        b.srcAccessMask=b.dstAccessMask;
        b.dstAccessMask=i?VK_ACCESS_SHADER_READ_BIT:
            (VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
    }
    qvkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,stages,0,0,NULL,0,NULL,2,barriers);
    std::swap(vk.sceneCopy,vk.previousColor);
    std::swap(vk.sceneCopyView,vk.previousColorView);
    std::swap(vk.sceneCopyDescriptor,vk.previousColorSet);
}

static void vk_ambient_occlusion() {
	const viewParms_t &view = backEnd.viewParms;
	const float *p = view.projectionMatrix;
	if (!vk.aoActive || (r_vkAOIntensity->value <= 0 && r_vkContactShadows->value <= 0 && !r_vkFinish->value && !r_vkReflections->value && !r_vkAtmosphere->value && !r_vkSun->value && !r_vkGI->value) || (backEnd.refdef.rdflags & RDF_NOWORLDMODEL) ||
		view.portalView != PV_NONE || view.viewportWidth != glConfig.vidWidth ||
		view.viewportHeight != glConfig.vidHeight || p[14] >= 0.0f || p[5] == 0.0f) return;
	RuntimeProfileScope ambientTiming(RuntimeStage::AmbientPass);
	vec4_t params[4] = {{ p[10], p[14], fabsf(p[5]) * glConfig.vidHeight * 0.5f, r_vkAOIntensity->value }, {}};
	Com_Memcpy(params[1], backEnd.materialLight, sizeof(vec4_t));
	params[1][3] *= r_vkContactShadows->value;
	// World up and the map's sun direction in the same frame as the depth rays.
	for(int i=0;i<3;i++) {
		const int axis=(i+1)%3;
		const float sign=i==2 ? 1.0f : -1.0f;
		params[2][i]=sign*DotProduct(view.ori.axis[axis],tr.sunDirection);
		params[3][i]=sign*view.ori.axis[axis][2];
	}
	// Pack a local light-grid sample and haze weight into a float-exact 24 bit integer.
	vec3_t ambient={},directed={},dir={},origin;
	VectorCopy(view.ori.origin,origin);
	int packed=int(63*r_vkAtmosphere->value+0.5f);
	if(r_vkReflections->value>0 && tr.world && tr.world->lightGridArray && tr.world->numGridArrayElements>0 &&
		R_LightForPoint(origin,ambient,directed,dir)) {
		for(int j=0;j<3;j++)
			packed |= int(63*Com_Clamp(0,1,(ambient[j]+0.35f*directed[j])/255.0f)+0.5f) << (6+6*j);
	}
	params[2][3]=float(packed);
	params[3][3]=float(int(255*Com_Clamp(0,1,backEnd.refdef.skyExposure)+0.5f)*65536+int(255*r_vkFinish->value+0.5f)*256+int(255*r_vkReflections->value+0.5f));
	vk_copy_scene();
	vk_ao_depth_transition(true);
	vk_ambient_timestamp(false);
	vk_begin_render_pass(vk.render_pass.ao.handle, vk.framebuffers.ao, qfalse, glConfig.vidWidth, glConfig.vidHeight);
	qvkCmdBindPipeline(vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.ao_pipeline);
	qvkCmdBindDescriptorSets(vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk.pipeline_layout_post_process, 0, 1, &vk.ao_descriptor, 0, NULL);
	qvkCmdBindDescriptorSets(vk.cmd->command_buffer,VK_PIPELINE_BIND_POINT_GRAPHICS,
		vk.pipeline_layout_post_process,1,1,&vk.sceneCopyDescriptor,0,NULL);
    const VkDescriptorSet history[]={vk.previousColorSet,vk.previousDepthSet};
    qvkCmdBindDescriptorSets(vk.cmd->command_buffer,VK_PIPELINE_BIND_POINT_GRAPHICS,
        vk.pipeline_layout_post_process,3,2,history,0,NULL);
	RB_BindWorldLighting();
	qvkCmdPushConstants(vk.cmd->command_buffer, vk.pipeline_layout_post_process,
		VK_SHADER_STAGE_FRAGMENT_BIT, 64, sizeof(params), params);
	qvkCmdDraw(vk.cmd->command_buffer, 4, 1, 0, 0);
	vk_end_render_pass();
    vk_ambient_timestamp(true);
    vk.temporalValid=vk.previousDepth && vk.worldLightReady;
    if(vk.temporalValid)vk_save_temporal_depth();
    else vk_ao_depth_transition(false);
}

qboolean vk_bloom( void )
{
	uint32_t i;

	if ( vk.renderPassIndex == RENDER_PASS_SCREENMAP )
		return qfalse;

	if ( backEnd.doneBloom || !backEnd.doneSurfaces || !vk.fboActive )
		return qfalse;

	vk_end_render_pass(); // end main
	vk_ambient_occlusion();

	// bloom extraction
	vk_begin_bloom_extract_render_pass();
	qvkCmdBindPipeline( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.bloom_extract_pipeline );
	// A static scissor bind invalidates the previously set dynamic state.
	// ~0U cannot be a valid scissor width (offset + extent <= INT32_MAX).
	vk.cmd->scissor_rect.extent.width = ~0U;
	qvkCmdBindDescriptorSets( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout_post_process, 0, 1, &vk.color_descriptor, 0, NULL );
	qvkCmdDraw( vk.cmd->command_buffer, 4, 1, 0, 0 );
	vk_end_render_pass();

	for ( i = 0; i < VK_NUM_BLUR_PASSES * 2; i += 2 ) {
		// horizontal blur
		vk_begin_bloom_blur_render_pass( i + 0 );
		qvkCmdBindPipeline( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.bloom_blur_pipeline[i + 0] );
		vk.cmd->scissor_rect.extent.width = ~0U;
		qvkCmdBindDescriptorSets( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout_post_process, 0, 1, &vk.bloom_image_descriptor[i + 0], 0, NULL );
		qvkCmdDraw (vk.cmd->command_buffer, 4, 1, 0, 0);
		vk_end_render_pass();

		// vectical blur
		vk_begin_bloom_blur_render_pass( i + 1 );
		qvkCmdBindPipeline( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.bloom_blur_pipeline[i + 1] );
		vk.cmd->scissor_rect.extent.width = ~0U;
		qvkCmdBindDescriptorSets( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout_post_process, 0, 1, &vk.bloom_image_descriptor[i + 1], 0, NULL );
		qvkCmdDraw( vk.cmd->command_buffer, 4, 1, 0, 0 );
		vk_end_render_pass();
	}

	vk_begin_post_blend_render_pass( vk.render_pass.bloom.blend.handle, qfalse ); // begin post-bloom
	{
		VkDescriptorSet dset[VK_NUM_BLUR_PASSES];

		for ( i = 0; i < VK_NUM_BLUR_PASSES; i++ )
			dset[i] = vk.bloom_image_descriptor[(i + 1) * 2];

		// blend downscaled buffers to main fbo
		qvkCmdBindPipeline( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.bloom_blend_pipeline );
		vk.cmd->scissor_rect.extent.width = ~0U;
		qvkCmdBindDescriptorSets( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout_blend, 0, ARRAY_LEN(dset), dset, 0, NULL );
		qvkCmdDraw( vk.cmd->command_buffer, 4, 1, 0, 0 );
	}

	if ( vk.cmd->last_pipeline != VK_NULL_HANDLE )
	{
		// restore last pipeline
		qvkCmdBindPipeline( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.cmd->last_pipeline );

		vk_update_mvp( NULL );

		// force depth range and viewport/scissor updates
		vk.cmd->depth_range = DEPTH_RANGE_COUNT;

		uint32_t offsets[VK_DESC_UNIFORM_COUNT], offset_count;

		// restore clobbered descriptor sets
		for ( i = 0; i < VK_DESC_COUNT; i++ ) {
			if ( vk.cmd->descriptor_set.current[i] != VK_NULL_HANDLE ) {
				if ( /*i == VK_DESC_STORAGE ||*/ i == VK_DESC_UNIFORM ) {
					offset_count = VK_DESC_UNIFORM_COUNT;
					Com_Memcpy(offsets, vk.cmd->descriptor_set.offset, sizeof(offsets));

					qvkCmdBindDescriptorSets( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout, i, 1, &vk.cmd->descriptor_set.current[i], offset_count, offsets );
				}
				else
					qvkCmdBindDescriptorSets( vk.cmd->command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout, i, 1, &vk.cmd->descriptor_set.current[i], 0, NULL );
			}
		}
	}

	backEnd.doneBloom = qtrue;

	return qtrue;
}
