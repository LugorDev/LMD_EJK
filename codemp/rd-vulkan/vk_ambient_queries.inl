// Optional timing for the first ambient pass of each command buffer.
// No extra submits, waits or readbacks while a slot is in flight.
namespace {
struct AmbientQueries {
    VkQueryPool pool = VK_NULL_HANDLE;
    PFN_vkDestroyQueryPool destroy = nullptr;
    PFN_vkCmdResetQueryPool reset = nullptr;
    PFN_vkCmdWriteTimestamp stamp = nullptr;
    PFN_vkGetQueryPoolResults read = nullptr;
    enum Phase { Idle, Ready, Started, Recorded };
    Phase phase[NUM_COMMAND_BUFFERS] = {};
    bool tried = false;
    uint64_t mask = 0, samples = 0;
    double periodMs = 0, total = 0, peak = 0;

    void init() {
        tried = true;
        uint32_t count = 0;
        qvkGetPhysicalDeviceQueueFamilyProperties(vk.physical_device,&count,nullptr);
        if (vk.queue_family_index >= count) return;
        std::vector<VkQueueFamilyProperties> families(count);
        qvkGetPhysicalDeviceQueueFamilyProperties(vk.physical_device,&count,families.data());
        if (vk.queue_family_index >= count) return;
        unsigned bits = families[vk.queue_family_index].timestampValidBits;
        if (!bits || bits > 64) return;
        VkPhysicalDeviceProperties props;
        qvkGetPhysicalDeviceProperties(vk.physical_device,&props);
        periodMs = props.limits.timestampPeriod * 1e-6;
        if (!(periodMs > 0)) return;
        mask = UINT64_MAX >> (64-bits);
        auto create = (PFN_vkCreateQueryPool)qvkGetDeviceProcAddr(vk.device,"vkCreateQueryPool");
        destroy = (PFN_vkDestroyQueryPool)qvkGetDeviceProcAddr(vk.device,"vkDestroyQueryPool");
        reset = (PFN_vkCmdResetQueryPool)qvkGetDeviceProcAddr(vk.device,"vkCmdResetQueryPool");
        stamp = (PFN_vkCmdWriteTimestamp)qvkGetDeviceProcAddr(vk.device,"vkCmdWriteTimestamp");
        read = (PFN_vkGetQueryPoolResults)qvkGetDeviceProcAddr(vk.device,"vkGetQueryPoolResults");
        if (!create || !destroy || !reset || !stamp || !read) return;
        VkQueryPoolCreateInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        info.queryType = VK_QUERY_TYPE_TIMESTAMP;
        info.queryCount = 2 * NUM_COMMAND_BUFFERS;
        VkQueryPool candidate = VK_NULL_HANDLE;
        VkResult result = create(vk.device,&info,nullptr,&candidate);
        if (result == VK_ERROR_DEVICE_LOST) vk_frame_check_result(result,"vkCreateQueryPool");
        if (result == VK_SUCCESS) pool = candidate;
    }
    void collect(unsigned slot) {
        if (phase[slot] != Recorded) return;
        phase[slot] = Idle;
        uint64_t ticks[2] = {};
        VkResult r = read(vk.device,pool,2*slot,2,sizeof(ticks),ticks,sizeof(uint64_t),VK_QUERY_RESULT_64_BIT);
        if (r == VK_NOT_READY) return;
        vk_frame_check_result(r,"vkGetQueryPoolResults");
        const double ms = ((ticks[1]-ticks[0]) & mask) * periodMs;
        ++samples;
        total += ms;
        if (ms > peak) peak = ms;
    }
    void begin(unsigned slot) {
        phase[slot] = Idle;
        if (vkRuntimeProfile.getLevel() < 2) return;
        if (!tried) {
            init();
            if (!pool) ri.Printf(PRINT_ALL,"GPU ambient timing unavailable\n");
        }
        if (!pool) return;
        reset(vk.cmd->command_buffer,pool,2*slot,2);
        phase[slot] = Ready;
    }
} ambientQueries;
}
void vk_ambient_timestamp(bool end) {
    auto &q = ambientQueries;
    const unsigned slot = vk.cmd_index;
    if (q.phase[slot] != (end ? AmbientQueries::Started : AmbientQueries::Ready)) return;
    q.stamp(vk.cmd->command_buffer,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,q.pool,2*slot+unsigned(end));
    q.phase[slot] = end ? AmbientQueries::Recorded : AmbientQueries::Started;
}
void vk_clear_ambient_times() {
    auto &q = ambientQueries;
    for (auto &p : q.phase) p = AmbientQueries::Idle;
    q.samples = 0;
    q.total = q.peak = 0;
}
void vk_report_ambient_times() {
    const auto &q = ambientQueries;
    if (q.samples) ri.Printf(PRINT_ALL,"GPUAMBIENT n=%llu mean=%.5f peak=%.5f ms\n",
        (unsigned long long)q.samples,q.total/q.samples,q.peak);
}
void vk_destroy_ambient_queries() {
    auto &q = ambientQueries;
    if (q.pool) {
        VkResult r = qvkDeviceWaitIdle(vk.device);
        if (r != VK_ERROR_DEVICE_LOST) vk_frame_check_result(r,"vkDeviceWaitIdle(timestamp)");
        q.destroy(vk.device,q.pool,nullptr);
    }
    q = AmbientQueries{};
}
