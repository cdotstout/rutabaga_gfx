// Copyright 2026 The Magma GPU Project
// SPDX-License-Identifier: MIT

#include <cstring>
#include <vector>

#include <gtest/gtest.h>

#include "magma_ffi_test_fixture.h"

namespace magma_test {
namespace {

void ReleasePhysicalDevices(std::vector<magma_physical_device_t>* devices) {
    for (auto& dev : *devices) {
        if (dev != nullptr) {
            EXPECT_EQ(magma_physical_device_release(&dev), MAGMA_STATUS_SUCCESS);
            EXPECT_EQ(dev, nullptr);
        }
    }
    devices->clear();
}

TEST(MagmaEnumerateTest, EnumerateAndIncompleteCapacity) {
    auto enum_info = MakeEnumerateInfo(MAGMA_DEVICE_TYPE_GPU);

    uint32_t count = 0;
    ASSERT_EQ(magma_enumerate_physical_devices(&enum_info, &count, nullptr),
              MAGMA_STATUS_SUCCESS);
    ASSERT_GT(count, 0u);

    // Zero-capacity buffer with non-null output must report INCOMPLETE.
    uint32_t zero_cap = 0;
    magma_physical_device_t dummy = nullptr;
    EXPECT_EQ(magma_enumerate_physical_devices(&enum_info, &zero_cap, &dummy),
              MAGMA_STATUS_INCOMPLETE);
    EXPECT_EQ(zero_cap, 0u);
    EXPECT_EQ(dummy, nullptr);

    std::vector<magma_physical_device_t> devices(count, nullptr);
    uint32_t enumerated = count;
    ASSERT_EQ(magma_enumerate_physical_devices(&enum_info, &enumerated, devices.data()),
              MAGMA_STATUS_SUCCESS);
    ASSERT_EQ(enumerated, count);
    EXPECT_NE(devices[0], nullptr);
    ReleasePhysicalDevices(&devices);

    // NULL info enumerates all available devices without filtering.
    uint32_t unfiltered_count = 0;
    ASSERT_EQ(magma_enumerate_physical_devices(nullptr, &unfiltered_count, nullptr),
              MAGMA_STATUS_SUCCESS);
    EXPECT_GE(unfiltered_count, count);
}

TEST(MagmaEnumerateTest, ValidationRejectsInvalidArgs) {
    auto valid_info = MakeEnumerateInfo(MAGMA_DEVICE_TYPE_GPU);

    EXPECT_EQ(magma_enumerate_physical_devices(&valid_info, nullptr, nullptr),
              MAGMA_STATUS_INVALID_ARGS);

    uint32_t count = 0;
    auto bad_stype = valid_info;
    bad_stype.header.s_type = static_cast<magma_structure_type_t>(0xdeadbeefu);
    EXPECT_EQ(magma_enumerate_physical_devices(&bad_stype, &count, nullptr),
              MAGMA_STATUS_INVALID_ARGS);

    auto bad_flags = valid_info;
    bad_flags.flags = 1;
    EXPECT_EQ(magma_enumerate_physical_devices(&bad_flags, &count, nullptr),
              MAGMA_STATUS_INVALID_ARGS);

    // Invalid MagmaVendorId discriminant must be rejected safely.
    auto bad_vendor = valid_info;
    bad_vendor.vendor_id = static_cast<magma_vendor_id_t>(0xffffu);
    EXPECT_EQ(magma_enumerate_physical_devices(&bad_vendor, &count, nullptr),
              MAGMA_STATUS_INVALID_ARGS);
}

TEST(MagmaEnumerateTest, FilterByDeviceTypeAndVendor) {
    uint32_t count = 0;
    ASSERT_EQ(magma_enumerate_physical_devices(nullptr, &count, nullptr), MAGMA_STATUS_SUCCESS);
    ASSERT_GT(count, 0u);

    std::vector<magma_physical_device_t> devices(count, nullptr);
    ASSERT_EQ(magma_enumerate_physical_devices(nullptr, &count, devices.data()),
              MAGMA_STATUS_SUCCESS);
    ASSERT_GT(count, 0u);

    struct magma_physical_device_info dev_info = {};
    dev_info.header.s_type = MAGMA_STRUCTURE_TYPE_PHYSICAL_DEVICE_INFO;
    dev_info.header.size = sizeof(dev_info);
    ASSERT_EQ(magma_physical_device_query(devices[0], &dev_info), MAGMA_STATUS_SUCCESS);
    const magma_vendor_id_t actual_vendor = dev_info.vendor_id;
    ReleasePhysicalDevices(&devices);

    // Filtering by GPU + actual vendor must return at least one matching device.
    auto matching_info = MakeEnumerateInfo(MAGMA_DEVICE_TYPE_GPU, actual_vendor);
    uint32_t matching_count = 0;
    ASSERT_EQ(magma_enumerate_physical_devices(&matching_info, &matching_count, nullptr),
              MAGMA_STATUS_SUCCESS);
    ASSERT_GT(matching_count, 0u);

    std::vector<magma_physical_device_t> matched(matching_count, nullptr);
    ASSERT_EQ(magma_enumerate_physical_devices(&matching_info, &matching_count, matched.data()),
              MAGMA_STATUS_SUCCESS);
    for (uint32_t i = 0; i < matching_count; i++) {
        struct magma_physical_device_info info = {};
        info.header.s_type = MAGMA_STRUCTURE_TYPE_PHYSICAL_DEVICE_INFO;
        info.header.size = sizeof(info);
        ASSERT_EQ(magma_physical_device_query(matched[i], &info), MAGMA_STATUS_SUCCESS);
        EXPECT_EQ(info.vendor_id, actual_vendor);
    }
    ReleasePhysicalDevices(&matched);

    // Filtering by a different vendor must only return devices from that vendor (typically 0).
    const magma_vendor_id_t other_vendor =
        (actual_vendor == MAGMA_VENDOR_ID_QUALCOMM) ? MAGMA_VENDOR_ID_AMD
                                                    : MAGMA_VENDOR_ID_QUALCOMM;
    auto other_info = MakeEnumerateInfo(MAGMA_DEVICE_TYPE_GPU, other_vendor);
    uint32_t other_count = 0;
    ASSERT_EQ(magma_enumerate_physical_devices(&other_info, &other_count, nullptr),
              MAGMA_STATUS_SUCCESS);
    if (other_count > 0) {
        std::vector<magma_physical_device_t> others(other_count, nullptr);
        ASSERT_EQ(magma_enumerate_physical_devices(&other_info, &other_count, others.data()),
                  MAGMA_STATUS_SUCCESS);
        for (uint32_t i = 0; i < other_count; i++) {
            struct magma_physical_device_info info = {};
            info.header.s_type = MAGMA_STRUCTURE_TYPE_PHYSICAL_DEVICE_INFO;
            info.header.size = sizeof(info);
            ASSERT_EQ(magma_physical_device_query(others[i], &info), MAGMA_STATUS_SUCCESS);
            EXPECT_EQ(info.vendor_id, other_vendor);
        }
        ReleasePhysicalDevices(&others);
    }

    // NPU-only filter returns 0 devices on GPU-only hosts.
    auto npu_info = MakeEnumerateInfo(MAGMA_DEVICE_TYPE_NPU);
    uint32_t npu_count = 0;
    EXPECT_EQ(magma_enumerate_physical_devices(&npu_info, &npu_count, nullptr),
              MAGMA_STATUS_SUCCESS);
    EXPECT_EQ(npu_count, 0u);

#if !defined(__Fuchsia__)
    // Chained fuchsia enumerate info in p_next must parse cleanly on non-Fuchsia hosts.
    struct magma_fuchsia_enumerate_info fuchsia_info = {};
    fuchsia_info.header.s_type = MAGMA_STRUCTURE_TYPE_FUCHSIA_ENUMERATE_INFO;
    fuchsia_info.header.size = sizeof(fuchsia_info);
    fuchsia_info.directory_channel = 0x1234;

    auto chained_info = MakeEnumerateInfo(MAGMA_DEVICE_TYPE_GPU);
    chained_info.header.p_next = &fuchsia_info;
    uint32_t chained_count = 0;
    EXPECT_EQ(magma_enumerate_physical_devices(&chained_info, &chained_count, nullptr),
              MAGMA_STATUS_SUCCESS);
    EXPECT_GT(chained_count, 0u);
#endif
}

TEST_F(MagmaFfiTest, PhysicalDeviceProperties) {
    const bool valid_vendor = dev_info_.vendor_id == MAGMA_VENDOR_ID_AMD ||
                              dev_info_.vendor_id == MAGMA_VENDOR_ID_ARM ||
                              dev_info_.vendor_id == MAGMA_VENDOR_ID_INTEL ||
                              dev_info_.vendor_id == MAGMA_VENDOR_ID_QUALCOMM ||
                              dev_info_.vendor_id == MAGMA_VENDOR_ID_VIRT_GPU;
    EXPECT_TRUE(valid_vendor) << "Unexpected vendor_id: 0x" << std::hex << dev_info_.vendor_id;

    EXPECT_GT(dev_info_.queue_family_count, 0u);
    for (uint32_t i = 0; i < dev_info_.queue_family_count; i++) {
        EXPECT_GT(dev_info_.queue_families[i].queue_count, 0u);
        EXPECT_NE(dev_info_.queue_families[i].queue_flags, 0u);
    }

    EXPECT_GT(mem_props_.memory_heap_count, 0u);
    EXPECT_LE(mem_props_.memory_heap_count, static_cast<uint32_t>(MAGMA_MAX_MEMORY_HEAPS));
    for (uint32_t i = 0; i < mem_props_.memory_heap_count; i++) {
        const struct magma_heap& h = mem_props_.memory_heaps[i];
        EXPECT_GT(h.heap_size, 0u);
        if (h.heap_flags & MAGMA_HEAP_FLAG_CPU_VISIBLE_BIT) {
            EXPECT_NE(h.supported_cache_modes, MAGMA_CACHE_MODE_NONE);
        } else {
            EXPECT_EQ(h.supported_cache_modes, MAGMA_CACHE_MODE_NONE);
        }

        struct magma_heap_budget budget = {};
        EXPECT_EQ(magma_device_get_memory_budget(device_, i, &budget), MAGMA_STATUS_SUCCESS);
    }

    struct magma_heap_budget invalid_budget = {};
    EXPECT_NE(
        magma_device_get_memory_budget(device_, mem_props_.memory_heap_count, &invalid_budget),
        MAGMA_STATUS_SUCCESS);

    EXPECT_NE(sync_props_.capabilities, 0u);
    EXPECT_GT(as_props_.va_size, 0u);
}

TEST_F(MagmaFfiTest, VendorQuery) {
    uint64_t query_id = 0;
    uint64_t wrong_vendor_query_id = 0;
    size_t expected_size = 0;
    switch (dev_info_.vendor_id) {
    case MAGMA_VENDOR_ID_AMD:
        query_id = MAGMA_AMDGPU_QUERY_DEVICE_INFO;
        wrong_vendor_query_id = MAGMA_INTEL_QUERY_DEVICE_INFO;
        expected_size = sizeof(struct magma_amdgpu_device_info);
        break;
    case MAGMA_VENDOR_ID_INTEL:
        query_id = MAGMA_INTEL_QUERY_DEVICE_INFO;
        wrong_vendor_query_id = MAGMA_AMDGPU_QUERY_DEVICE_INFO;
        expected_size = sizeof(struct magma_intel_device_info);
        break;
    case MAGMA_VENDOR_ID_QUALCOMM:
        query_id = MAGMA_ADRENO_QUERY_DEVICE_INFO;
        wrong_vendor_query_id = MAGMA_INTEL_QUERY_DEVICE_INFO;
        expected_size = sizeof(struct magma_adreno_device_info);
        break;
    case MAGMA_VENDOR_ID_ARM:
        query_id = MAGMA_ARM_QUERY_DEVICE_INFO;
        wrong_vendor_query_id = MAGMA_INTEL_QUERY_DEVICE_INFO;
        expected_size = sizeof(struct magma_arm_device_info);
        break;
    default:
        break;
    }

    if (query_id != 0) {
        // 1. Size probe (buffer == NULL).
        struct magma_vendor_query probe_query = {};
        probe_query.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
        probe_query.header.size = sizeof(probe_query);
        probe_query.query_id = query_id;
        ASSERT_EQ(magma_physical_device_query(physical_devices_[0], &probe_query),
                  MAGMA_STATUS_SUCCESS);
        EXPECT_EQ(probe_query.buffer_size, expected_size);

        // 2. Zero-capacity non-NULL buffer must return INCOMPLETE with required size.
        uint8_t dummy_byte = 0;
        struct magma_vendor_query zero_buf_query = {};
        zero_buf_query.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
        zero_buf_query.header.size = sizeof(zero_buf_query);
        zero_buf_query.query_id = query_id;
        zero_buf_query.buffer_size = 0;
        zero_buf_query.buffer = &dummy_byte;
        EXPECT_EQ(magma_physical_device_query(physical_devices_[0], &zero_buf_query),
                  MAGMA_STATUS_INCOMPLETE);
        EXPECT_EQ(zero_buf_query.buffer_size, expected_size);

        // 3. Chained core + vendor query (sync_properties -> vendor_query).
        std::vector<uint8_t> payload(expected_size, 0);
        struct magma_vendor_query full_query = {};
        full_query.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
        full_query.header.size = sizeof(full_query);
        full_query.query_id = query_id;
        full_query.buffer_size = expected_size;
        full_query.buffer = payload.data();

        struct magma_sync_properties sync_props = {};
        sync_props.header.s_type = MAGMA_STRUCTURE_TYPE_SYNC_PROPERTIES;
        sync_props.header.size = sizeof(sync_props);
        sync_props.header.p_next = &full_query;

        ASSERT_EQ(magma_physical_device_query(physical_devices_[0], &sync_props),
                  MAGMA_STATUS_SUCCESS);
        EXPECT_EQ(sync_props.capabilities, sync_props_.capabilities);
        EXPECT_EQ(full_query.buffer_size, expected_size);

        if (dev_info_.vendor_id == MAGMA_VENDOR_ID_INTEL) {
            struct magma_intel_device_info intel_info_chained = {};
            struct magma_vendor_query hwconfig_probe = {};
            hwconfig_probe.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
            hwconfig_probe.header.size = sizeof(hwconfig_probe);
            hwconfig_probe.query_id = MAGMA_INTEL_QUERY_HWCONFIG;

            struct magma_vendor_query intel_chained = {};
            intel_chained.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
            intel_chained.header.size = sizeof(intel_chained);
            intel_chained.header.p_next = &hwconfig_probe;
            intel_chained.query_id = MAGMA_INTEL_QUERY_DEVICE_INFO;
            intel_chained.buffer_size = sizeof(intel_info_chained);
            intel_chained.buffer = &intel_info_chained;

            ASSERT_EQ(magma_physical_device_query(physical_devices_[0], &intel_chained),
                      MAGMA_STATUS_SUCCESS);
            EXPECT_EQ(intel_chained.buffer_size, sizeof(intel_info_chained));
            EXPECT_EQ(std::memcmp(&intel_info_chained, payload.data(), expected_size), 0);

            if (hwconfig_probe.buffer_size > 0) {
                std::vector<uint8_t> hwcfg(static_cast<size_t>(hwconfig_probe.buffer_size), 0);
                struct magma_vendor_query hwconfig_full = {};
                hwconfig_full.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
                hwconfig_full.header.size = sizeof(hwconfig_full);
                hwconfig_full.query_id = MAGMA_INTEL_QUERY_HWCONFIG;
                hwconfig_full.buffer_size = hwconfig_probe.buffer_size;
                hwconfig_full.buffer = hwcfg.data();
                ASSERT_EQ(magma_physical_device_query(physical_devices_[0], &hwconfig_full),
                          MAGMA_STATUS_SUCCESS);
                EXPECT_EQ(hwconfig_full.buffer_size, hwconfig_probe.buffer_size);
            }
        }

        // 4. Oversized buffer must report exact payload size.
        std::vector<uint8_t> oversized_buf(expected_size + 64, 0);
        struct magma_vendor_query oversized_query = {};
        oversized_query.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
        oversized_query.header.size = sizeof(oversized_query);
        oversized_query.query_id = query_id;
        oversized_query.buffer_size = oversized_buf.size();
        oversized_query.buffer = oversized_buf.data();
        ASSERT_EQ(magma_physical_device_query(physical_devices_[0], &oversized_query),
                  MAGMA_STATUS_SUCCESS);
        EXPECT_EQ(oversized_query.buffer_size, expected_size);
        EXPECT_EQ(std::memcmp(oversized_buf.data(), payload.data(), expected_size), 0);

        // 5. Multi-node p_next chain: short buffer (INCOMPLETE) followed by full query.
        uint8_t short_buf[4] = {};
        std::vector<uint8_t> payload2(expected_size, 0);
        struct magma_vendor_query chained_full = {};
        chained_full.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
        chained_full.header.size = sizeof(chained_full);
        chained_full.query_id = query_id;
        chained_full.buffer_size = expected_size;
        chained_full.buffer = payload2.data();

        struct magma_vendor_query chained_short = {};
        chained_short.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
        chained_short.header.size = sizeof(chained_short);
        chained_short.header.p_next = &chained_full;
        chained_short.query_id = query_id;
        chained_short.buffer_size = sizeof(short_buf);
        chained_short.buffer = short_buf;

        EXPECT_EQ(magma_physical_device_query(physical_devices_[0], &chained_short),
                  MAGMA_STATUS_INCOMPLETE);
        EXPECT_EQ(chained_short.buffer_size, expected_size);
        EXPECT_EQ(std::memcmp(short_buf, payload.data(), sizeof(short_buf)), 0);
        EXPECT_EQ(chained_full.buffer_size, expected_size);
        EXPECT_EQ(std::memcmp(payload2.data(), payload.data(), expected_size), 0);

        // 6. Wrong-vendor query must return UNIMPLEMENTED.
        struct magma_vendor_query wrong_vendor = {};
        wrong_vendor.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
        wrong_vendor.header.size = sizeof(wrong_vendor);
        wrong_vendor.query_id = wrong_vendor_query_id;
        EXPECT_EQ(magma_physical_device_query(physical_devices_[0], &wrong_vendor),
                  MAGMA_STATUS_UNIMPLEMENTED);
    }

    // 7. Unknown vendor query ID must return UNIMPLEMENTED on every device.
    struct magma_vendor_query unknown_vendor = {};
    unknown_vendor.header.s_type = MAGMA_STRUCTURE_TYPE_VENDOR_QUERY;
    unknown_vendor.header.size = sizeof(unknown_vendor);
    unknown_vendor.query_id = 0x0000dead00000001ULL;
    EXPECT_EQ(magma_physical_device_query(physical_devices_[0], &unknown_vendor),
              MAGMA_STATUS_UNIMPLEMENTED);
}

}  // namespace
}  // namespace magma_test
