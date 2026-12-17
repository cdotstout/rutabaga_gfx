// Copyright 2026 The Magma GPU Project
// SPDX-License-Identifier: MIT

#include "fuchsia_sysmem.h"

#include <fidl/fuchsia.images2/cpp/wire.h>
#include <fidl/fuchsia.math/cpp/wire.h>
#include <fidl/fuchsia.sysmem2/cpp/wire.h>
#include <lib/zx/channel.h>
#include <zircon/process.h>
#include <zircon/syscalls.h>
#include <zircon/syscalls/object.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

static_assert(FUCHSIA_SYSMEM_FORMAT_INVALID ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kInvalid));
static_assert(FUCHSIA_SYSMEM_FORMAT_R8G8B8A8 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kR8G8B8A8));
static_assert(FUCHSIA_SYSMEM_FORMAT_BGRA32 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kB8G8R8A8));
static_assert(FUCHSIA_SYSMEM_FORMAT_I420 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kI420));
static_assert(FUCHSIA_SYSMEM_FORMAT_M420 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kM420));
static_assert(FUCHSIA_SYSMEM_FORMAT_NV12 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kNv12));
static_assert(FUCHSIA_SYSMEM_FORMAT_YUY2 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kYuy2));
static_assert(FUCHSIA_SYSMEM_FORMAT_MJPEG ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kMjpeg));
static_assert(FUCHSIA_SYSMEM_FORMAT_YV12 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kYv12));
static_assert(FUCHSIA_SYSMEM_FORMAT_BGR24 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kB8G8R8));
static_assert(FUCHSIA_SYSMEM_FORMAT_RGB565 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kR5G6B5));
static_assert(FUCHSIA_SYSMEM_FORMAT_RGB332 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kR3G3B2));
static_assert(FUCHSIA_SYSMEM_FORMAT_RGB2220 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kR2G2B2X2));
static_assert(FUCHSIA_SYSMEM_FORMAT_L8 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kL8));
static_assert(FUCHSIA_SYSMEM_FORMAT_R8 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kR8));
static_assert(FUCHSIA_SYSMEM_FORMAT_R8G8 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kR8G8));
static_assert(FUCHSIA_SYSMEM_FORMAT_A2R10G10B10 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kA2R10G10B10));
static_assert(FUCHSIA_SYSMEM_FORMAT_A2B10G10R10 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kA2B10G10R10));
static_assert(FUCHSIA_SYSMEM_FORMAT_P010 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kP010));
static_assert(FUCHSIA_SYSMEM_FORMAT_R8G8B8 ==
              static_cast<uint32_t>(fuchsia_images2::PixelFormat::kR8G8B8));

static_assert(FUCHSIA_SYSMEM_FORMAT_MODIFIER_LINEAR ==
              static_cast<uint64_t>(fuchsia_images2::PixelFormatModifier::kLinear));
static_assert(FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_X_TILED ==
              static_cast<uint64_t>(fuchsia_images2::PixelFormatModifier::kIntelI915XTiled));
static_assert(FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_Y_TILED ==
              static_cast<uint64_t>(fuchsia_images2::PixelFormatModifier::kIntelI915YTiled));
static_assert(FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_YF_TILED ==
              static_cast<uint64_t>(fuchsia_images2::PixelFormatModifier::kIntelI915YfTiled));
static_assert(FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_Y_TILED_CCS ==
              static_cast<uint64_t>(fuchsia_images2::PixelFormatModifier::kIntelI915YTiledCcs));
static_assert(FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_YF_TILED_CCS ==
              static_cast<uint64_t>(fuchsia_images2::PixelFormatModifier::kIntelI915YfTiledCcs));

constexpr uint32_t kDefaultVulkanUsage =
    fuchsia_sysmem2::wire::kVulkanImageUsageTransientAttachment |
    fuchsia_sysmem2::wire::kVulkanImageUsageStencilAttachment |
    fuchsia_sysmem2::wire::kVulkanImageUsageInputAttachment |
    fuchsia_sysmem2::wire::kVulkanImageUsageColorAttachment |
    fuchsia_sysmem2::wire::kVulkanImageUsageTransferSrc |
    fuchsia_sysmem2::wire::kVulkanImageUsageTransferDst |
    fuchsia_sysmem2::wire::kVulkanImageUsageStorage |
    fuchsia_sysmem2::wire::kVulkanImageUsageSampled;

zx_status_t SysmemErrorToZxStatus(fuchsia_sysmem2::Error error) {
  switch (error) {
    case fuchsia_sysmem2::Error::kProtocolDeviation:
      return ZX_ERR_INVALID_ARGS;
    case fuchsia_sysmem2::Error::kNotFound:
      return ZX_ERR_NOT_FOUND;
    case fuchsia_sysmem2::Error::kHandleAccessDenied:
      return ZX_ERR_ACCESS_DENIED;
    case fuchsia_sysmem2::Error::kNoMemory:
      return ZX_ERR_NO_MEMORY;
    case fuchsia_sysmem2::Error::kConstraintsIntersectionEmpty:
      return ZX_ERR_NOT_SUPPORTED;
    case fuchsia_sysmem2::Error::kPending:
      return ZX_ERR_SHOULD_WAIT;
    case fuchsia_sysmem2::Error::kTooManyGroupChildCombinations:
      return ZX_ERR_OUT_OF_RANGE;
    case fuchsia_sysmem2::Error::kInvalid:
    case fuchsia_sysmem2::Error::kUnspecified:
    default:
      return ZX_ERR_INTERNAL;
  }
}

struct SizeU {
  uint32_t width = 0;
  uint32_t height = 0;
};

struct StoredImageFormatConstraints {
  fuchsia_images2::PixelFormat pixel_format = fuchsia_images2::PixelFormat::kInvalid;
  std::optional<fuchsia_images2::PixelFormatModifier> pixel_format_modifier;
  std::vector<fuchsia_images2::ColorSpace> color_spaces;
  std::optional<SizeU> min_size;
  std::optional<SizeU> max_size;
  std::optional<SizeU> size_alignment;
  std::optional<uint32_t> min_bytes_per_row;
  std::optional<uint32_t> max_bytes_per_row;
  std::optional<uint32_t> bytes_per_row_divisor;
  std::optional<SizeU> required_max_size;
  std::optional<SizeU> pad_for_block_size;
};

fuchsia_images2::PixelFormatModifier EffectiveModifier(
    const StoredImageFormatConstraints& c) {
  return c.pixel_format_modifier.value_or(fuchsia_images2::PixelFormatModifier::kLinear);
}

bool RoundUpU32(uint32_t val, uint32_t align, uint32_t* out) {
  if (align == 0) {
    return false;
  }
  uint64_t rem = val % align;
  uint64_t res = rem == 0 ? val : static_cast<uint64_t>(val) + (align - rem);
  if (res > std::numeric_limits<uint32_t>::max()) {
    return false;
  }
  *out = static_cast<uint32_t>(res);
  return true;
}

bool RoundUpU64(uint64_t val, uint64_t align, uint64_t* out) {
  if (align == 0) {
    return false;
  }
  uint64_t rem = val % align;
  if (rem == 0) {
    *out = val;
    return true;
  }
  uint64_t add = align - rem;
  if (val > std::numeric_limits<uint64_t>::max() - add) {
    return false;
  }
  *out = val + add;
  return true;
}

uint32_t StrideBytesPerWidthPixel(uint32_t pixel_format) {
  switch (pixel_format) {
    case FUCHSIA_SYSMEM_FORMAT_R8G8B8A8:
    case FUCHSIA_SYSMEM_FORMAT_R8G8B8X8:
    case FUCHSIA_SYSMEM_FORMAT_BGRA32:
    case FUCHSIA_SYSMEM_FORMAT_B8G8R8X8:
    case FUCHSIA_SYSMEM_FORMAT_A2R10G10B10:
    case FUCHSIA_SYSMEM_FORMAT_A2B10G10R10:
      return 4;
    case FUCHSIA_SYSMEM_FORMAT_BGR24:
    case FUCHSIA_SYSMEM_FORMAT_R8G8B8:
      return 3;
    case FUCHSIA_SYSMEM_FORMAT_RGB565:
    case FUCHSIA_SYSMEM_FORMAT_R8G8:
    case FUCHSIA_SYSMEM_FORMAT_YUY2:
    case FUCHSIA_SYSMEM_FORMAT_P010:
      return 2;
    case FUCHSIA_SYSMEM_FORMAT_RGB332:
    case FUCHSIA_SYSMEM_FORMAT_RGB2220:
    case FUCHSIA_SYSMEM_FORMAT_L8:
    case FUCHSIA_SYSMEM_FORMAT_R8:
    case FUCHSIA_SYSMEM_FORMAT_I420:
    case FUCHSIA_SYSMEM_FORMAT_M420:
    case FUCHSIA_SYSMEM_FORMAT_NV12:
    case FUCHSIA_SYSMEM_FORMAT_YV12:
      return 1;
    default:
      return 0;
  }
}

bool Is8888Rgb(uint32_t pixel_format) {
  return pixel_format == FUCHSIA_SYSMEM_FORMAT_R8G8B8A8 ||
         pixel_format == FUCHSIA_SYSMEM_FORMAT_R8G8B8X8 ||
         pixel_format == FUCHSIA_SYSMEM_FORMAT_BGRA32 ||
         pixel_format == FUCHSIA_SYSMEM_FORMAT_B8G8R8X8;
}

bool IsIntelTiledModifier(uint64_t modifier) {
  return modifier == FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_X_TILED ||
         modifier == FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_Y_TILED ||
         modifier == FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_YF_TILED ||
         modifier == FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_Y_TILED_CCS ||
         modifier == FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_YF_TILED_CCS;
}

bool IntelModifierHasCcs(uint64_t modifier) {
  return modifier == FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_Y_TILED_CCS ||
         modifier == FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_YF_TILED_CCS;
}

struct IntelTiling {
  uint32_t tile_rows;
  uint32_t bytes_per_row_per_tile;
};

IntelTiling GetIntelTiling(uint64_t modifier) {
  if (modifier == FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_X_TILED) {
    return {8, 512};
  }
  return {32, 128};
}

bool ComputeMinimumRowBytes(const StoredImageFormatConstraints& c,
                            uint32_t width,
                            uint32_t format_divisor,
                            uint32_t* row_bytes_out) {
  uint32_t aligned_width = width;
  if (c.size_alignment.has_value()) {
    if (!RoundUpU32(width, c.size_alignment->width, &aligned_width)) {
      return false;
    }
  }
  if (c.min_size.has_value() && aligned_width < c.min_size->width) {
    return false;
  }
  if (c.max_size.has_value() && aligned_width > c.max_size->width) {
    return false;
  }

  uint32_t bpp = StrideBytesPerWidthPixel(static_cast<uint32_t>(c.pixel_format));
  if (bpp == 0) {
    return false;
  }
  uint64_t non_padding = static_cast<uint64_t>(aligned_width) * bpp;
  if (non_padding > std::numeric_limits<uint32_t>::max()) {
    return false;
  }

  uint32_t min_bpr = std::max(static_cast<uint32_t>(non_padding), c.min_bytes_per_row.value_or(0));
  uint32_t constraint_div = c.bytes_per_row_divisor.value_or(1);
  if (constraint_div == 0 || format_divisor == 0) {
    return false;
  }
  uint64_t lcm_div = std::lcm(static_cast<uint64_t>(constraint_div),
                              static_cast<uint64_t>(format_divisor));
  if (lcm_div > std::numeric_limits<uint32_t>::max()) {
    return false;
  }

  uint32_t bpr = 0;
  if (!RoundUpU32(min_bpr, static_cast<uint32_t>(lcm_div), &bpr)) {
    return false;
  }
  if (c.max_bytes_per_row.has_value() && bpr > *c.max_bytes_per_row) {
    return false;
  }
  if (bpr == 0) {
    return false;
  }
  *row_bytes_out = bpr;
  return true;
}

bool ComputeImagePlanes(const StoredImageFormatConstraints& c,
                        uint32_t width,
                        uint32_t height,
                        fuchsia_sysmem_image_plane_t* planes_out) {
  for (uint32_t i = 0; i < FUCHSIA_SYSMEM_MAX_IMAGE_PLANES; ++i) {
    planes_out[i].byte_offset = 0;
    planes_out[i].bytes_per_row = 0;
  }

  if (c.min_size.has_value() && (width < c.min_size->width || height < c.min_size->height)) {
    return false;
  }
  if (c.max_size.has_value() && (width > c.max_size->width || height > c.max_size->height)) {
    return false;
  }
  if (c.size_alignment.has_value()) {
    if (c.size_alignment->width == 0 || c.size_alignment->height == 0 ||
        (width % c.size_alignment->width) != 0 || (height % c.size_alignment->height) != 0) {
      return false;
    }
  }

  uint32_t fmt = static_cast<uint32_t>(c.pixel_format);
  uint64_t modifier = static_cast<uint64_t>(EffectiveModifier(c));

  if (modifier == FUCHSIA_SYSMEM_FORMAT_MODIFIER_LINEAR) {
    uint32_t bpr = 0;
    if (!ComputeMinimumRowBytes(c, width, 1, &bpr)) {
      return false;
    }

    planes_out[0].byte_offset = 0;
    planes_out[0].bytes_per_row = bpr;

    if (fmt == FUCHSIA_SYSMEM_FORMAT_NV12 || fmt == FUCHSIA_SYSMEM_FORMAT_P010) {
      uint64_t offset1 = static_cast<uint64_t>(height) * bpr;
      if (offset1 > std::numeric_limits<uint32_t>::max()) {
        return false;
      }
      planes_out[1].byte_offset = static_cast<uint32_t>(offset1);
      planes_out[1].bytes_per_row = bpr;
    } else if (fmt == FUCHSIA_SYSMEM_FORMAT_I420 || fmt == FUCHSIA_SYSMEM_FORMAT_YV12) {
      uint64_t luma_bytes = static_cast<uint64_t>(height) * bpr;
      uint64_t chroma_rows = 0;
      if (!RoundUpU64(height, 2, &chroma_rows)) {
        return false;
      }
      chroma_rows /= 2;
      uint64_t chroma_bpr = bpr / 2;
      uint64_t offset2 = luma_bytes + chroma_rows * chroma_bpr;
      if (luma_bytes > std::numeric_limits<uint32_t>::max() ||
          offset2 > std::numeric_limits<uint32_t>::max()) {
        return false;
      }
      planes_out[1].byte_offset = static_cast<uint32_t>(luma_bytes);
      planes_out[1].bytes_per_row = static_cast<uint32_t>(chroma_bpr);
      planes_out[2].byte_offset = static_cast<uint32_t>(offset2);
      planes_out[2].bytes_per_row = static_cast<uint32_t>(chroma_bpr);
    }
    return true;
  }

  if (IsIntelTiledModifier(modifier)) {
    bool has_ccs = IntelModifierHasCcs(modifier);
    if (has_ccs && !Is8888Rgb(fmt)) {
      return false;
    }
    if (!Is8888Rgb(fmt) && fmt != FUCHSIA_SYSMEM_FORMAT_NV12) {
      return false;
    }

    constexpr uint32_t kTileByteSize = 4096;
    constexpr uint32_t kCcsPlane = 3;
    constexpr uint32_t kCcsTileWidthRatio = 32;
    constexpr uint32_t kCcsTileHeightRatio = 16;

    IntelTiling tiling = GetIntelTiling(modifier);
    uint32_t bpr = 0;
    if (!ComputeMinimumRowBytes(c, width, tiling.bytes_per_row_per_tile, &bpr)) {
      return false;
    }

    uint32_t num_planes = (fmt == FUCHSIA_SYSMEM_FORMAT_NV12) ? 2 : 1;
    uint64_t running_offset = 0;
    uint32_t plane0_width_in_tiles = 0;

    for (uint32_t plane = 0; plane < num_planes; ++plane) {
      uint32_t plane_height = height;
      if (fmt == FUCHSIA_SYSMEM_FORMAT_NV12 && plane == 1) {
        if (!RoundUpU32(height, 2, &plane_height)) {
          return false;
        }
        plane_height /= 2;
      }
      uint32_t width_in_tiles = 0;
      uint32_t height_in_tiles = 0;
      if (!RoundUpU32(bpr, tiling.bytes_per_row_per_tile, &width_in_tiles) ||
          !RoundUpU32(plane_height, tiling.tile_rows, &height_in_tiles)) {
        return false;
      }
      width_in_tiles /= tiling.bytes_per_row_per_tile;
      height_in_tiles /= tiling.tile_rows;

      if (plane == 0) {
        plane0_width_in_tiles = width_in_tiles;
      }

      uint64_t row_bytes = static_cast<uint64_t>(width_in_tiles) * tiling.bytes_per_row_per_tile;
      if (running_offset > std::numeric_limits<uint32_t>::max() ||
          row_bytes > std::numeric_limits<uint32_t>::max()) {
        return false;
      }
      planes_out[plane].byte_offset = static_cast<uint32_t>(running_offset);
      planes_out[plane].bytes_per_row = static_cast<uint32_t>(row_bytes);

      uint64_t plane_bytes =
          static_cast<uint64_t>(width_in_tiles) * height_in_tiles * kTileByteSize;
      running_offset += plane_bytes;
    }

    if (has_ccs) {
      uint32_t ccs_width_tiles = 0;
      if (!RoundUpU32(plane0_width_in_tiles, kCcsTileWidthRatio, &ccs_width_tiles)) {
        return false;
      }
      ccs_width_tiles /= kCcsTileWidthRatio;
      // CCS is always Y-tiled (128 bytes per row per tile).
      uint64_t ccs_row_bytes = static_cast<uint64_t>(ccs_width_tiles) * 128;
      if (running_offset > std::numeric_limits<uint32_t>::max() ||
          ccs_row_bytes > std::numeric_limits<uint32_t>::max()) {
        return false;
      }
      planes_out[kCcsPlane].byte_offset = static_cast<uint32_t>(running_offset);
      planes_out[kCcsPlane].bytes_per_row = static_cast<uint32_t>(ccs_row_bytes);
      (void)kCcsTileHeightRatio;
    }
    return true;
  }

  return false;
}

StoredImageFormatConstraints ExtractWireImageFormatConstraints(
    const fuchsia_sysmem2::wire::ImageFormatConstraints& wire) {
  StoredImageFormatConstraints out;
  if (wire.has_pixel_format()) {
    out.pixel_format = wire.pixel_format();
  }
  if (wire.has_pixel_format_modifier()) {
    out.pixel_format_modifier = wire.pixel_format_modifier();
  }
  if (wire.has_color_spaces()) {
    out.color_spaces.reserve(wire.color_spaces().size());
    for (const auto& cs : wire.color_spaces()) {
      out.color_spaces.push_back(cs);
    }
  }
  if (wire.has_min_size()) {
    out.min_size = SizeU{wire.min_size().width, wire.min_size().height};
  }
  if (wire.has_max_size()) {
    out.max_size = SizeU{wire.max_size().width, wire.max_size().height};
  }
  if (wire.has_size_alignment()) {
    out.size_alignment = SizeU{wire.size_alignment().width, wire.size_alignment().height};
  }
  if (wire.has_min_bytes_per_row()) {
    out.min_bytes_per_row = wire.min_bytes_per_row();
  }
  if (wire.has_max_bytes_per_row()) {
    out.max_bytes_per_row = wire.max_bytes_per_row();
  }
  if (wire.has_bytes_per_row_divisor()) {
    out.bytes_per_row_divisor = wire.bytes_per_row_divisor();
  }
  if (wire.has_required_max_size()) {
    out.required_max_size = SizeU{wire.required_max_size().width, wire.required_max_size().height};
  }
  return out;
}

fuchsia_sysmem2::wire::ImageFormatConstraints BuildWireImageFormatConstraints(
    fidl::AnyArena& arena, const StoredImageFormatConstraints& src) {
  auto builder = fuchsia_sysmem2::wire::ImageFormatConstraints::Builder(arena);
  builder.pixel_format(src.pixel_format);
  if (src.pixel_format_modifier.has_value()) {
    builder.pixel_format_modifier(*src.pixel_format_modifier);
  }
  if (!src.color_spaces.empty()) {
    fidl::VectorView<fuchsia_images2::ColorSpace> cs_view(arena, src.color_spaces.size());
    for (size_t i = 0; i < src.color_spaces.size(); ++i) {
      cs_view[i] = src.color_spaces[i];
    }
    builder.color_spaces(cs_view);
  }
  if (src.min_size.has_value()) {
    builder.min_size(fuchsia_math::wire::SizeU{src.min_size->width, src.min_size->height});
  }
  if (src.max_size.has_value()) {
    builder.max_size(fuchsia_math::wire::SizeU{src.max_size->width, src.max_size->height});
  }
  if (src.min_bytes_per_row.has_value()) {
    builder.min_bytes_per_row(*src.min_bytes_per_row);
  }
  if (src.bytes_per_row_divisor.has_value()) {
    builder.bytes_per_row_divisor(*src.bytes_per_row_divisor);
  }
  if (src.required_max_size.has_value()) {
    builder.required_max_size(
        fuchsia_math::wire::SizeU{src.required_max_size->width, src.required_max_size->height});
  }
  if (src.pad_for_block_size.has_value()) {
    builder.pad_for_block_size(
        fuchsia_math::wire::SizeU{src.pad_for_block_size->width, src.pad_for_block_size->height});
  }
  return builder.Build();
}

}  // namespace

struct fuchsia_sysmem_connection {
  explicit fuchsia_sysmem_connection(fidl::ClientEnd<fuchsia_sysmem2::Allocator> client_end)
      : allocator(std::move(client_end)) {
    char proc_name[ZX_MAX_NAME_LEN] = {};
    zx_object_get_property(zx_process_self(), ZX_PROP_NAME, proc_name, sizeof(proc_name));
    proc_name[ZX_MAX_NAME_LEN - 1] = '\0';

    zx_info_handle_basic_t info = {};
    zx_object_get_info(zx_process_self(), ZX_INFO_HANDLE_BASIC, &info, sizeof(info), nullptr,
                       nullptr);

    std::string name_str(proc_name);
    const size_t max_len = std::min(
        name_str.size(),
        static_cast<size_t>(fuchsia_sysmem2::wire::kMaxClientNameLength - 16));
    std::string debug_name = "sysmem[" + name_str.substr(0, max_len) + "]";

    fidl::Arena arena;
    auto req = fuchsia_sysmem2::wire::AllocatorSetDebugClientInfoRequest::Builder(arena)
                   .name(fidl::StringView::FromExternal(debug_name))
                   .id(info.koid)
                   .Build();
    (void)allocator->SetDebugClientInfo(req);
  }

  fidl::WireSyncClient<fuchsia_sysmem2::Allocator> allocator;
};

struct fuchsia_sysmem_buffer_constraints {
  explicit fuchsia_sysmem_buffer_constraints(
      const fuchsia_sysmem_buffer_format_constraints_t& c)
      : min_buffer_count(c.count),
        secure_permitted(c.secure_permitted),
        secure_required(c.secure_required),
        ram_domain_supported(c.ram_domain_supported),
        cpu_domain_supported(c.cpu_domain_supported),
        min_size_bytes(c.min_size_bytes) {
    if (c.options & FUCHSIA_SYSMEM_BUFFER_FORMAT_CONSTRAINT_OPTIONS_EXTRA_COUNTS) {
      max_buffer_count = c.max_buffer_count;
      min_buffer_count_for_camping = c.min_buffer_count_for_camping;
      min_buffer_count_for_dedicated_slack = c.min_buffer_count_for_dedicated_slack;
      min_buffer_count_for_shared_slack = c.min_buffer_count_for_shared_slack;
    }
  }

  bool MergeRawConstraints() {
    if (merge_result_.has_value()) {
      return *merge_result_;
    }
    merged_image_constraints_.clear();
    for (const auto& in_c : raw_image_constraints_) {
      size_t j = 0;
      for (; j < merged_image_constraints_.size(); ++j) {
        const auto& out_c = merged_image_constraints_[j];
        if (in_c.pixel_format == out_c.pixel_format &&
            EffectiveModifier(in_c) == EffectiveModifier(out_c)) {
          break;
        }
      }
      if (j == merged_image_constraints_.size()) {
        if (merged_image_constraints_.size() >=
            fuchsia_sysmem2::wire::kMaxCountBufferCollectionConstraintsImageFormatConstraints) {
          merge_result_ = false;
          return false;
        }
        merged_image_constraints_.push_back(in_c);
        continue;
      }

      auto& out_c = merged_image_constraints_[j];
      if (in_c.min_bytes_per_row.has_value()) {
        out_c.min_bytes_per_row =
            std::max(out_c.min_bytes_per_row.value_or(0), *in_c.min_bytes_per_row);
      }
      if (in_c.required_max_size.has_value()) {
        SizeU cur = out_c.required_max_size.value_or(SizeU{0, 0});
        out_c.required_max_size =
            SizeU{std::max(cur.width, in_c.required_max_size->width),
                  std::max(cur.height, in_c.required_max_size->height)};
      }
      if (in_c.bytes_per_row_divisor.has_value()) {
        out_c.bytes_per_row_divisor =
            std::max(out_c.bytes_per_row_divisor.value_or(0), *in_c.bytes_per_row_divisor);
      }
      if (in_c.pad_for_block_size.has_value()) {
        SizeU cur = out_c.pad_for_block_size.value_or(SizeU{0, 0});
        out_c.pad_for_block_size =
            SizeU{std::max(cur.width, in_c.pad_for_block_size->width),
                  std::max(cur.height, in_c.pad_for_block_size->height)};
      }

      std::unordered_set<uint32_t> cs_set;
      for (const auto& cs : out_c.color_spaces) {
        cs_set.insert(static_cast<uint32_t>(cs));
      }
      for (const auto& cs : in_c.color_spaces) {
        cs_set.insert(static_cast<uint32_t>(cs));
      }
      if (cs_set.size() > fuchsia_sysmem2::wire::kMaxCountImageFormatConstraintsColorSpaces) {
        merge_result_ = false;
        return false;
      }
      out_c.color_spaces.clear();
      out_c.color_spaces.reserve(cs_set.size());
      for (uint32_t cs : cs_set) {
        out_c.color_spaces.push_back(static_cast<fuchsia_images2::ColorSpace>(cs));
      }
    }
    merge_result_ = true;
    return true;
  }

  uint32_t min_buffer_count = 0;
  uint32_t max_buffer_count = 0;
  uint32_t min_buffer_count_for_camping = 0;
  uint32_t min_buffer_count_for_dedicated_slack = 0;
  uint32_t min_buffer_count_for_shared_slack = 0;
  bool secure_permitted = false;
  bool secure_required = false;
  bool ram_domain_supported = false;
  bool cpu_domain_supported = false;
  uint32_t min_size_bytes = 0;

  std::optional<bool> merge_result_;
  std::vector<StoredImageFormatConstraints> raw_image_constraints_;
  std::vector<StoredImageFormatConstraints> merged_image_constraints_;
};

struct fuchsia_sysmem_buffer_collection {
  ~fuchsia_sysmem_buffer_collection() {
    if (collection.is_valid()) {
      (void)collection->Release();
    }
  }

  fidl::WireSyncClient<fuchsia_sysmem2::BufferCollection> collection;
};

struct fuchsia_sysmem_collection_info {
  uint32_t buffer_count = 0;
  uint32_t coherency_domain = FUCHSIA_SYSMEM_COHERENCY_DOMAIN_CPU;
  bool is_secure = false;
  std::optional<StoredImageFormatConstraints> image_format_constraints;
};

extern "C" {

zx_status_t fuchsia_sysmem_connection_import(
    zx_handle_t allocator_channel,
    fuchsia_sysmem_connection_t* connection_out) {
  if (allocator_channel == ZX_HANDLE_INVALID || !connection_out) {
    if (allocator_channel != ZX_HANDLE_INVALID) {
      zx_handle_close(allocator_channel);
    }
    return ZX_ERR_INVALID_ARGS;
  }
  fidl::ClientEnd<fuchsia_sysmem2::Allocator> client_end{zx::channel(allocator_channel)};
  *connection_out = new fuchsia_sysmem_connection(std::move(client_end));
  return ZX_OK;
}

void fuchsia_sysmem_connection_release(fuchsia_sysmem_connection_t connection) {
  delete connection;
}

zx_status_t fuchsia_sysmem_connection_allocate_buffer(
    fuchsia_sysmem_connection_t connection,
    uint32_t flags,
    uint64_t size,
    zx_handle_t* vmo_handle_out) {
  if (!connection || size == 0 || size > std::numeric_limits<uint32_t>::max() ||
      !vmo_handle_out) {
    return ZX_ERR_INVALID_ARGS;
  }

  auto endpoints = fidl::CreateEndpoints<fuchsia_sysmem2::BufferCollection>();
  if (!endpoints.is_ok()) {
    return endpoints.status_value();
  }

  {
    fidl::Arena arena;
    auto alloc_req =
        fuchsia_sysmem2::wire::AllocatorAllocateNonSharedCollectionRequest::Builder(arena)
            .collection_request(std::move(endpoints->server))
            .Build();
    auto alloc_res = connection->allocator->AllocateNonSharedCollection(alloc_req);
    if (!alloc_res.ok()) {
      return alloc_res.status();
    }
  }

  fidl::WireSyncClient<fuchsia_sysmem2::BufferCollection> collection(std::move(endpoints->client));

  std::string buffer_name = (flags & FUCHSIA_SYSMEM_ALLOC_FLAG_PROTECTED)
                                ? "SysmemProtectedBuffer"
                                : "SysmemUnprotectedBuffer";
  if (flags & FUCHSIA_SYSMEM_ALLOC_FLAG_FOR_CLIENT) {
    buffer_name += "ForClient";
  }

  {
    fidl::Arena arena;
    auto name_req = fuchsia_sysmem2::wire::NodeSetNameRequest::Builder(arena)
                        .priority(10)
                        .name(fidl::StringView::FromExternal(buffer_name))
                        .Build();
    (void)collection->SetName(name_req);
  }

  {
    fidl::Arena arena;
    auto usage = fuchsia_sysmem2::wire::BufferUsage::Builder(arena)
                     .vulkan(kDefaultVulkanUsage)
                     .Build();

    auto bmc_builder = fuchsia_sysmem2::wire::BufferMemoryConstraints::Builder(arena)
                           .min_size_bytes(size)
                           .inaccessible_domain_supported(true);
    if (flags & FUCHSIA_SYSMEM_ALLOC_FLAG_PROTECTED) {
      bmc_builder.secure_required(true)
          .cpu_domain_supported(false)
          .ram_domain_supported(false);
    }

    auto constraints = fuchsia_sysmem2::wire::BufferCollectionConstraints::Builder(arena)
                           .usage(usage)
                           .min_buffer_count_for_camping(1)
                           .buffer_memory_constraints(bmc_builder.Build())
                           .Build();

    auto set_req = fuchsia_sysmem2::wire::BufferCollectionSetConstraintsRequest::Builder(arena)
                       .constraints(constraints)
                       .Build();
    auto set_res = collection->SetConstraints(set_req);
    if (!set_res.ok()) {
      (void)collection->Release();
      return set_res.status();
    }
  }

  auto wait_res = collection->WaitForAllBuffersAllocated();
  (void)collection->Release();

  if (!wait_res.ok()) {
    return wait_res.status();
  }
  if (wait_res->is_error()) {
    return SysmemErrorToZxStatus(wait_res->error_value());
  }

  const auto& info = wait_res->value()->buffer_collection_info();
  if (!info.has_buffers() || info.buffers().size() != 1 || !info.buffers()[0].has_vmo() ||
      !info.buffers()[0].vmo().is_valid()) {
    return ZX_ERR_INTERNAL;
  }

  // Release ownership of the VMO handle to the caller.
  *vmo_handle_out = const_cast<zx::vmo&>(info.buffers()[0].vmo()).release();
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_connection_import_buffer_collection(
    fuchsia_sysmem_connection_t connection,
    zx_handle_t token_handle,
    fuchsia_sysmem_buffer_collection_t* collection_out) {
  if (!connection || !collection_out) {
    if (token_handle != ZX_HANDLE_INVALID) {
      zx_handle_close(token_handle);
    }
    return ZX_ERR_INVALID_ARGS;
  }

  if (token_handle == ZX_HANDLE_INVALID) {
    auto token_endpoints = fidl::CreateEndpoints<fuchsia_sysmem2::BufferCollectionToken>();
    if (!token_endpoints.is_ok()) {
      return token_endpoints.status_value();
    }
    fidl::Arena arena;
    auto alloc_req =
        fuchsia_sysmem2::wire::AllocatorAllocateSharedCollectionRequest::Builder(arena)
            .token_request(std::move(token_endpoints->server))
            .Build();
    auto alloc_res = connection->allocator->AllocateSharedCollection(alloc_req);
    if (!alloc_res.ok()) {
      return alloc_res.status();
    }
    token_handle = token_endpoints->client.TakeChannel().release();
  }

  auto endpoints = fidl::CreateEndpoints<fuchsia_sysmem2::BufferCollection>();
  if (!endpoints.is_ok()) {
    zx_handle_close(token_handle);
    return endpoints.status_value();
  }

  fidl::Arena arena;
  auto bind_req =
      fuchsia_sysmem2::wire::AllocatorBindSharedCollectionRequest::Builder(arena)
          .token(fidl::ClientEnd<fuchsia_sysmem2::BufferCollectionToken>(zx::channel(token_handle)))
          .buffer_collection_request(std::move(endpoints->server))
          .Build();
  auto bind_res = connection->allocator->BindSharedCollection(bind_req);
  if (!bind_res.ok()) {
    return bind_res.status();
  }

  auto* col = new fuchsia_sysmem_buffer_collection();
  col->collection =
      fidl::WireSyncClient<fuchsia_sysmem2::BufferCollection>(std::move(endpoints->client));
  *collection_out = col;
  return ZX_OK;
}

void fuchsia_sysmem_buffer_collection_release(
    fuchsia_sysmem_buffer_collection_t collection) {
  delete collection;
}

zx_status_t fuchsia_sysmem_connection_create_buffer_constraints(
    fuchsia_sysmem_connection_t connection,
    const fuchsia_sysmem_buffer_format_constraints_t* buffer_constraints,
    fuchsia_sysmem_buffer_constraints_t* constraints_out) {
  if (!connection || !buffer_constraints || !constraints_out) {
    return ZX_ERR_INVALID_ARGS;
  }
  if (buffer_constraints->options &
      ~FUCHSIA_SYSMEM_BUFFER_FORMAT_CONSTRAINT_OPTIONS_EXTRA_COUNTS) {
    return ZX_ERR_INVALID_ARGS;
  }
  if (buffer_constraints->secure_required && !buffer_constraints->secure_permitted) {
    return ZX_ERR_INVALID_ARGS;
  }
  *constraints_out = new fuchsia_sysmem_buffer_constraints(*buffer_constraints);
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_buffer_constraints_set_format(
    fuchsia_sysmem_buffer_constraints_t constraints,
    uint32_t index,
    const fuchsia_sysmem_image_format_constraints_t* format_constraints) {
  if (!constraints || !format_constraints) {
    return ZX_ERR_INVALID_ARGS;
  }
  if (index != constraints->raw_image_constraints_.size() ||
      constraints->merge_result_.has_value()) {
    return ZX_ERR_INVALID_ARGS;
  }

  StoredImageFormatConstraints c;
  c.max_size = SizeU{16384, 16384};
  if (format_constraints->min_bytes_per_row != 0) {
    c.min_bytes_per_row = format_constraints->min_bytes_per_row;
  }
  if (format_constraints->width > 0 || format_constraints->height > 0) {
    c.required_max_size = SizeU{format_constraints->width, format_constraints->height};
  }
  if (format_constraints->pad_for_block_width > 0 ||
      format_constraints->pad_for_block_height > 0) {
    c.pad_for_block_size =
        SizeU{format_constraints->pad_for_block_width, format_constraints->pad_for_block_height};
  }

  bool is_yuv = false;
  switch (format_constraints->image_format) {
    case FUCHSIA_SYSMEM_FORMAT_NV12:
    case FUCHSIA_SYSMEM_FORMAT_I420:
    case FUCHSIA_SYSMEM_FORMAT_M420:
    case FUCHSIA_SYSMEM_FORMAT_YV12:
    case FUCHSIA_SYSMEM_FORMAT_YUY2:
    case FUCHSIA_SYSMEM_FORMAT_MJPEG:
    case FUCHSIA_SYSMEM_FORMAT_P010:
      is_yuv = true;
      c.pixel_format = static_cast<fuchsia_images2::PixelFormat>(format_constraints->image_format);
      break;
    case FUCHSIA_SYSMEM_FORMAT_R8G8B8A8:
    case FUCHSIA_SYSMEM_FORMAT_R8G8B8X8:
    case FUCHSIA_SYSMEM_FORMAT_BGRA32:
    case FUCHSIA_SYSMEM_FORMAT_B8G8R8X8:
    case FUCHSIA_SYSMEM_FORMAT_RGB565:
    case FUCHSIA_SYSMEM_FORMAT_BGR24:
    case FUCHSIA_SYSMEM_FORMAT_R8G8B8:
    case FUCHSIA_SYSMEM_FORMAT_RGB332:
    case FUCHSIA_SYSMEM_FORMAT_RGB2220:
    case FUCHSIA_SYSMEM_FORMAT_L8:
    case FUCHSIA_SYSMEM_FORMAT_R8:
    case FUCHSIA_SYSMEM_FORMAT_R8G8:
    case FUCHSIA_SYSMEM_FORMAT_A2R10G10B10:
    case FUCHSIA_SYSMEM_FORMAT_A2B10G10R10:
      c.pixel_format = static_cast<fuchsia_images2::PixelFormat>(format_constraints->image_format);
      break;
    default:
      return ZX_ERR_INVALID_ARGS;
  }

  if (is_yuv) {
    c.color_spaces = {
        fuchsia_images2::ColorSpace::kRec601Ntsc,
        fuchsia_images2::ColorSpace::kRec601NtscFullRange,
        fuchsia_images2::ColorSpace::kRec601Pal,
        fuchsia_images2::ColorSpace::kRec601PalFullRange,
        fuchsia_images2::ColorSpace::kRec709,
    };
  } else {
    c.color_spaces = {fuchsia_images2::ColorSpace::kSrgb};
  }

  if (format_constraints->has_format_modifier) {
    c.pixel_format_modifier =
        static_cast<fuchsia_images2::PixelFormatModifier>(format_constraints->format_modifier);
  }
  if (format_constraints->bytes_per_row_divisor > 1) {
    c.bytes_per_row_divisor = format_constraints->bytes_per_row_divisor;
  }

  constraints->raw_image_constraints_.push_back(std::move(c));
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_buffer_constraints_set_colorspaces(
    fuchsia_sysmem_buffer_constraints_t constraints,
    uint32_t index,
    uint32_t color_space_count,
    const uint32_t* color_spaces) {
  if (!constraints || (color_space_count > 0 && !color_spaces)) {
    return ZX_ERR_INVALID_ARGS;
  }
  if (index >= constraints->raw_image_constraints_.size() ||
      constraints->merge_result_.has_value()) {
    return ZX_ERR_INVALID_ARGS;
  }
  if (color_space_count > fuchsia_sysmem2::wire::kMaxCountImageFormatConstraintsColorSpaces) {
    return ZX_ERR_INVALID_ARGS;
  }
  auto& out = constraints->raw_image_constraints_[index].color_spaces;
  out.clear();
  out.reserve(color_space_count);
  for (uint32_t i = 0; i < color_space_count; ++i) {
    out.push_back(static_cast<fuchsia_images2::ColorSpace>(color_spaces[i]));
  }
  return ZX_OK;
}

void fuchsia_sysmem_buffer_constraints_release(
    fuchsia_sysmem_buffer_constraints_t constraints) {
  delete constraints;
}

zx_status_t fuchsia_sysmem_buffer_collection_set_constraints(
    fuchsia_sysmem_buffer_collection_t collection,
    fuchsia_sysmem_buffer_constraints_t constraints) {
  if (!collection || !constraints) {
    return ZX_ERR_INVALID_ARGS;
  }
  if (!constraints->MergeRawConstraints()) {
    return ZX_ERR_INTERNAL;
  }

  const char* buffer_name = constraints->secure_required ? "VulkanProtectedSysmemShared"
                                                         : "VulkanUnprotectedSysmemShared";
  {
    constexpr uint32_t kVulkanPriority = 5;
    fidl::Arena arena;
    auto name_req = fuchsia_sysmem2::wire::NodeSetNameRequest::Builder(arena)
                        .priority(kVulkanPriority)
                        .name(fidl::StringView::FromExternal(buffer_name))
                        .Build();
    auto name_res = collection->collection->SetName(name_req);
    if (!name_res.ok()) {
      return name_res.status();
    }
  }

  fidl::Arena arena;
  auto usage = fuchsia_sysmem2::wire::BufferUsage::Builder(arena)
                   .vulkan(kDefaultVulkanUsage)
                   .Build();

  auto bmc_builder = fuchsia_sysmem2::wire::BufferMemoryConstraints::Builder(arena)
                         .inaccessible_domain_supported(constraints->secure_permitted)
                         .ram_domain_supported(constraints->ram_domain_supported)
                         .cpu_domain_supported(constraints->cpu_domain_supported);
  if (constraints->secure_required) {
    bmc_builder.secure_required(true);
  }
  if (constraints->min_size_bytes != 0) {
    bmc_builder.min_size_bytes(constraints->min_size_bytes);
  }

  auto bcc_builder = fuchsia_sysmem2::wire::BufferCollectionConstraints::Builder(arena)
                         .usage(usage)
                         .buffer_memory_constraints(bmc_builder.Build());
  if (constraints->min_buffer_count != 0) {
    bcc_builder.min_buffer_count(constraints->min_buffer_count);
  }
  if (constraints->max_buffer_count != 0) {
    bcc_builder.max_buffer_count(constraints->max_buffer_count);
  }
  if (constraints->min_buffer_count_for_camping != 0) {
    bcc_builder.min_buffer_count_for_camping(constraints->min_buffer_count_for_camping);
  }
  if (constraints->min_buffer_count_for_dedicated_slack != 0) {
    bcc_builder.min_buffer_count_for_dedicated_slack(
        constraints->min_buffer_count_for_dedicated_slack);
  }
  if (constraints->min_buffer_count_for_shared_slack != 0) {
    bcc_builder.min_buffer_count_for_shared_slack(constraints->min_buffer_count_for_shared_slack);
  }

  if (!constraints->merged_image_constraints_.empty()) {
    fidl::VectorView<fuchsia_sysmem2::wire::ImageFormatConstraints> ifc_view(
        arena, constraints->merged_image_constraints_.size());
    for (size_t i = 0; i < constraints->merged_image_constraints_.size(); ++i) {
      ifc_view[i] =
          BuildWireImageFormatConstraints(arena, constraints->merged_image_constraints_[i]);
    }
    bcc_builder.image_format_constraints(ifc_view);
  }

  auto set_req = fuchsia_sysmem2::wire::BufferCollectionSetConstraintsRequest::Builder(arena)
                     .constraints(bcc_builder.Build())
                     .Build();
  auto set_res = collection->collection->SetConstraints(set_req);
  if (!set_res.ok()) {
    return set_res.status();
  }
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_buffer_collection_get_collection_info(
    fuchsia_sysmem_buffer_collection_t collection,
    fuchsia_sysmem_collection_info_t* collection_info_out) {
  if (!collection || !collection_info_out) {
    return ZX_ERR_INVALID_ARGS;
  }

  auto wait_res = collection->collection->WaitForAllBuffersAllocated();
  if (!wait_res.ok()) {
    return wait_res.status();
  }
  if (wait_res->is_error()) {
    return SysmemErrorToZxStatus(wait_res->error_value());
  }

  const auto& bci = wait_res->value()->buffer_collection_info();
  if (!bci.has_buffers() || !bci.has_settings() || !bci.settings().has_buffer_settings() ||
      !bci.settings().buffer_settings().has_coherency_domain()) {
    return ZX_ERR_INTERNAL;
  }

  const auto& bs = bci.settings().buffer_settings();
  uint32_t coherency = FUCHSIA_SYSMEM_COHERENCY_DOMAIN_CPU;
  switch (bs.coherency_domain()) {
    case fuchsia_sysmem2::CoherencyDomain::kCpu:
      coherency = FUCHSIA_SYSMEM_COHERENCY_DOMAIN_CPU;
      break;
    case fuchsia_sysmem2::CoherencyDomain::kRam:
      coherency = FUCHSIA_SYSMEM_COHERENCY_DOMAIN_RAM;
      break;
    case fuchsia_sysmem2::CoherencyDomain::kInaccessible:
      coherency = FUCHSIA_SYSMEM_COHERENCY_DOMAIN_INACCESSIBLE;
      break;
    default:
      return ZX_ERR_INTERNAL;
  }

  auto info = std::make_unique<fuchsia_sysmem_collection_info>();
  info->buffer_count = static_cast<uint32_t>(bci.buffers().size());
  info->coherency_domain = coherency;
  info->is_secure = bs.has_is_secure() && bs.is_secure();
  if (bci.settings().has_image_format_constraints()) {
    info->image_format_constraints =
        ExtractWireImageFormatConstraints(bci.settings().image_format_constraints());
  }

  *collection_info_out = info.release();
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_buffer_collection_get_buffer_handle(
    fuchsia_sysmem_buffer_collection_t collection,
    uint32_t index,
    zx_handle_t* vmo_handle_out,
    uint32_t* vmo_offset_out) {
  if (!collection || !vmo_handle_out || !vmo_offset_out) {
    return ZX_ERR_INVALID_ARGS;
  }

  auto wait_res = collection->collection->WaitForAllBuffersAllocated();
  if (!wait_res.ok()) {
    return wait_res.status();
  }
  if (wait_res->is_error()) {
    return SysmemErrorToZxStatus(wait_res->error_value());
  }

  const auto& bci = wait_res->value()->buffer_collection_info();
  if (!bci.has_buffers() || index >= bci.buffers().size()) {
    return ZX_ERR_INVALID_ARGS;
  }
  const auto& buf = bci.buffers()[index];
  if (!buf.has_vmo() || !buf.vmo().is_valid()) {
    return ZX_ERR_INTERNAL;
  }
  uint64_t usable_start = buf.has_vmo_usable_start() ? buf.vmo_usable_start() : 0;
  if (usable_start > std::numeric_limits<uint32_t>::max()) {
    return ZX_ERR_OUT_OF_RANGE;
  }

  *vmo_handle_out = const_cast<zx::vmo&>(buf.vmo()).release();
  *vmo_offset_out = static_cast<uint32_t>(usable_start);
  return ZX_OK;
}

void fuchsia_sysmem_collection_info_release(
    fuchsia_sysmem_collection_info_t collection_info) {
  delete collection_info;
}

zx_status_t fuchsia_sysmem_collection_info_get_plane_info_with_size(
    fuchsia_sysmem_collection_info_t collection_info,
    uint32_t width,
    uint32_t height,
    fuchsia_sysmem_image_plane_t* image_planes_out) {
  if (!collection_info || !image_planes_out ||
      !collection_info->image_format_constraints.has_value()) {
    return ZX_ERR_INVALID_ARGS;
  }
  if (!ComputeImagePlanes(*collection_info->image_format_constraints, width, height,
                          image_planes_out)) {
    return ZX_ERR_INVALID_ARGS;
  }
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_collection_info_get_format(
    fuchsia_sysmem_collection_info_t collection_info,
    uint32_t* format_out) {
  if (!collection_info || !format_out) {
    return ZX_ERR_INVALID_ARGS;
  }
  if (!collection_info->image_format_constraints.has_value()) {
    *format_out = FUCHSIA_SYSMEM_FORMAT_INVALID;
    return ZX_OK;
  }
  *format_out = static_cast<uint32_t>(collection_info->image_format_constraints->pixel_format);
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_collection_info_get_format_modifier(
    fuchsia_sysmem_collection_info_t collection_info,
    bool* has_format_modifier_out,
    uint64_t* format_modifier_out) {
  if (!collection_info || !has_format_modifier_out || !format_modifier_out) {
    return ZX_ERR_INVALID_ARGS;
  }
  if (!collection_info->image_format_constraints.has_value()) {
    *has_format_modifier_out = false;
    *format_modifier_out = FUCHSIA_SYSMEM_FORMAT_MODIFIER_LINEAR;
    return ZX_OK;
  }
  auto modifier = EffectiveModifier(*collection_info->image_format_constraints);
  *has_format_modifier_out = (modifier != fuchsia_images2::PixelFormatModifier::kLinear);
  *format_modifier_out = static_cast<uint64_t>(modifier);
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_collection_info_get_color_space(
    fuchsia_sysmem_collection_info_t collection_info,
    uint32_t* color_space_out) {
  if (!collection_info || !color_space_out ||
      !collection_info->image_format_constraints.has_value() ||
      collection_info->image_format_constraints->color_spaces.empty()) {
    return ZX_ERR_INVALID_ARGS;
  }
  *color_space_out =
      static_cast<uint32_t>(collection_info->image_format_constraints->color_spaces[0]);
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_collection_info_get_coherency_domain(
    fuchsia_sysmem_collection_info_t collection_info,
    uint32_t* coherency_domain_out) {
  if (!collection_info || !coherency_domain_out) {
    return ZX_ERR_INVALID_ARGS;
  }
  *coherency_domain_out = collection_info->coherency_domain;
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_collection_info_get_buffer_count(
    fuchsia_sysmem_collection_info_t collection_info,
    uint32_t* count_out) {
  if (!collection_info || !count_out) {
    return ZX_ERR_INVALID_ARGS;
  }
  *count_out = collection_info->buffer_count;
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_collection_info_get_is_secure(
    fuchsia_sysmem_collection_info_t collection_info,
    bool* is_secure_out) {
  if (!collection_info || !is_secure_out) {
    return ZX_ERR_INVALID_ARGS;
  }
  *is_secure_out = collection_info->is_secure;
  return ZX_OK;
}

zx_status_t fuchsia_sysmem_collection_info_get_format_index(
    fuchsia_sysmem_collection_info_t collection_info,
    fuchsia_sysmem_buffer_constraints_t constraints,
    bool* format_valid_out,
    uint32_t format_valid_count) {
  if (!collection_info || !constraints || (format_valid_count > 0 && !format_valid_out)) {
    return ZX_ERR_INVALID_ARGS;
  }
  const auto& raw = constraints->raw_image_constraints_;
  if (format_valid_count < raw.size()) {
    return ZX_ERR_INVALID_ARGS;
  }
  for (uint32_t i = 0; i < format_valid_count; ++i) {
    format_valid_out[i] = false;
  }
  if (!collection_info->image_format_constraints.has_value()) {
    return ZX_OK;
  }
  const auto& out = *collection_info->image_format_constraints;

  for (size_t i = 0; i < raw.size(); ++i) {
    const auto& in = raw[i];
    if (out.pixel_format != in.pixel_format) {
      continue;
    }
    if (EffectiveModifier(out) != EffectiveModifier(in)) {
      continue;
    }
    if (out.min_bytes_per_row.value_or(0) < in.min_bytes_per_row.value_or(0)) {
      continue;
    }
    SizeU out_req = out.required_max_size.value_or(SizeU{0, 0});
    SizeU in_req = in.required_max_size.value_or(SizeU{0, 0});
    if (out_req.width < in_req.width || out_req.height < in_req.height) {
      continue;
    }
    uint32_t out_div = out.bytes_per_row_divisor.value_or(1);
    uint32_t in_div = in.bytes_per_row_divisor.value_or(1);
    if (in_div == 0 || (out_div % in_div) != 0) {
      continue;
    }

    bool all_cs_found = true;
    for (const auto& out_cs : out.color_spaces) {
      if (std::find(in.color_spaces.begin(), in.color_spaces.end(), out_cs) ==
          in.color_spaces.end()) {
        all_cs_found = false;
        break;
      }
    }
    if (!all_cs_found) {
      continue;
    }

    format_valid_out[i] = true;
  }
  return ZX_OK;
}

}  // extern "C"
