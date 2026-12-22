include("${CMAKE_CURRENT_LIST_DIR}/patch_file.cmake")

patch("bgfx/src/renderer_mtl.mm"
        "		_commandBuffer.addScheduledHandler(setTimestamp, &m_result[offset].m_begin);
		_commandBuffer.addCompletedHandler(setTimestamp, &m_result[offset].m_end);
"
        "		Result* result = &m_result[offset];
		const double frequency = double(m_frequency);
		[_commandBuffer.m_obj addCompletedHandler: ^(id<MTLCommandBuffer> _done)
			{
				result->m_begin = uint64_t(_done.GPUStartTime * frequency);
				result->m_end   = uint64_t(_done.GPUEndTime * frequency);
			}
		];
")
patch("bgfx/src/renderer_mtl.mm"
        "	static void setTimestamp(void* _data)
	{
		*( (int64_t*)_data) = bx::getHPCounter();
	}

"
        "")
