// Copyright 2026 The Magma GPU Project
// SPDX-License-Identifier: MIT

#ifndef FUCHSIA_SYSMEM_H_
#define FUCHSIA_SYSMEM_H_

#include <stdbool.h>
#include <stdint.h>
#include <zircon/types.h>

#if defined(__cplusplus)
extern "C" {
#endif

// Opaque handle representing a fuchsia.sysmem2.Allocator connection.
typedef struct fuchsia_sysmem_connection* fuchsia_sysmem_connection_t;

// Opaque handle representing a fuchsia.sysmem2.BufferCollection.
typedef struct fuchsia_sysmem_buffer_collection* fuchsia_sysmem_buffer_collection_t;

// Opaque handle representing a set of constraints on a sysmem buffer collection
// (similar to fuchsia.sysmem2.BufferCollectionConstraints).
typedef struct fuchsia_sysmem_buffer_constraints* fuchsia_sysmem_buffer_constraints_t;

// Opaque handle representing the negotiated settings of an allocated buffer
// collection (similar to fuchsia.sysmem2.BufferCollectionInfo).
typedef struct fuchsia_sysmem_collection_info* fuchsia_sysmem_collection_info_t;

#define FUCHSIA_SYSMEM_MAX_IMAGE_PLANES ((uint32_t)4)

// Pixel formats. Values match fuchsia.images2.PixelFormat.
typedef uint32_t fuchsia_sysmem_format_t;
#define FUCHSIA_SYSMEM_FORMAT_INVALID ((fuchsia_sysmem_format_t)0)
#define FUCHSIA_SYSMEM_FORMAT_R8G8B8A8 ((fuchsia_sysmem_format_t)1)
#define FUCHSIA_SYSMEM_FORMAT_BGRA32 ((fuchsia_sysmem_format_t)101)
#define FUCHSIA_SYSMEM_FORMAT_I420 ((fuchsia_sysmem_format_t)102)
#define FUCHSIA_SYSMEM_FORMAT_M420 ((fuchsia_sysmem_format_t)103)
#define FUCHSIA_SYSMEM_FORMAT_NV12 ((fuchsia_sysmem_format_t)104)
#define FUCHSIA_SYSMEM_FORMAT_YUY2 ((fuchsia_sysmem_format_t)105)
#define FUCHSIA_SYSMEM_FORMAT_MJPEG ((fuchsia_sysmem_format_t)106)
#define FUCHSIA_SYSMEM_FORMAT_YV12 ((fuchsia_sysmem_format_t)107)
#define FUCHSIA_SYSMEM_FORMAT_BGR24 ((fuchsia_sysmem_format_t)108)
#define FUCHSIA_SYSMEM_FORMAT_RGB565 ((fuchsia_sysmem_format_t)109)
#define FUCHSIA_SYSMEM_FORMAT_RGB332 ((fuchsia_sysmem_format_t)110)
#define FUCHSIA_SYSMEM_FORMAT_RGB2220 ((fuchsia_sysmem_format_t)111)
#define FUCHSIA_SYSMEM_FORMAT_L8 ((fuchsia_sysmem_format_t)112)
#define FUCHSIA_SYSMEM_FORMAT_R8 ((fuchsia_sysmem_format_t)113)
#define FUCHSIA_SYSMEM_FORMAT_R8G8 ((fuchsia_sysmem_format_t)114)
#define FUCHSIA_SYSMEM_FORMAT_A2R10G10B10 ((fuchsia_sysmem_format_t)115)
#define FUCHSIA_SYSMEM_FORMAT_A2B10G10R10 ((fuchsia_sysmem_format_t)116)
#define FUCHSIA_SYSMEM_FORMAT_P010 ((fuchsia_sysmem_format_t)117)
#define FUCHSIA_SYSMEM_FORMAT_R8G8B8 ((fuchsia_sysmem_format_t)118)
#define FUCHSIA_SYSMEM_FORMAT_R8G8B8X8 ((fuchsia_sysmem_format_t)119)
#define FUCHSIA_SYSMEM_FORMAT_B8G8R8X8 ((fuchsia_sysmem_format_t)120)

// Pixel format modifiers. Values match fuchsia.images2.PixelFormatModifier.
typedef uint64_t fuchsia_sysmem_format_modifier_t;
#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_LINEAR ((fuchsia_sysmem_format_modifier_t)0x0000000000000000ull)
#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_X_TILED \
  ((fuchsia_sysmem_format_modifier_t)0x0100000000000001ull)
#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_Y_TILED \
  ((fuchsia_sysmem_format_modifier_t)0x0100000000000002ull)
#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_YF_TILED \
  ((fuchsia_sysmem_format_modifier_t)0x0100000000000003ull)
#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_Y_TILED_CCS \
  ((fuchsia_sysmem_format_modifier_t)0x0100000001000002ull)
#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_INTEL_YF_TILED_CCS \
  ((fuchsia_sysmem_format_modifier_t)0x0100000001000003ull)

#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_ARM_AFBC_16X16 \
  ((fuchsia_sysmem_format_modifier_t)0x0800000000000001ull)
#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_ARM_AFBC_32X8 \
  ((fuchsia_sysmem_format_modifier_t)0x0800000000000002ull)
#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_ARM_LINEAR_TE \
  ((fuchsia_sysmem_format_modifier_t)0x0800000000001000ull)
#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_ARM_AFBC_16X16_TE \
  ((fuchsia_sysmem_format_modifier_t)0x0800000000001001ull)
#define FUCHSIA_SYSMEM_FORMAT_MODIFIER_ARM_AFBC_32X8_TE \
  ((fuchsia_sysmem_format_modifier_t)0x0800000000001002ull)

// Color spaces. Values match fuchsia.images2.ColorSpace.
typedef uint32_t fuchsia_sysmem_colorspace_t;
#define FUCHSIA_SYSMEM_COLORSPACE_INVALID ((fuchsia_sysmem_colorspace_t)0)
#define FUCHSIA_SYSMEM_COLORSPACE_SRGB ((fuchsia_sysmem_colorspace_t)1)
#define FUCHSIA_SYSMEM_COLORSPACE_REC601_NTSC ((fuchsia_sysmem_colorspace_t)2)
#define FUCHSIA_SYSMEM_COLORSPACE_REC601_NTSC_FULL_RANGE ((fuchsia_sysmem_colorspace_t)3)
#define FUCHSIA_SYSMEM_COLORSPACE_REC601_PAL ((fuchsia_sysmem_colorspace_t)4)
#define FUCHSIA_SYSMEM_COLORSPACE_REC601_PAL_FULL_RANGE ((fuchsia_sysmem_colorspace_t)5)
#define FUCHSIA_SYSMEM_COLORSPACE_REC709 ((fuchsia_sysmem_colorspace_t)6)
#define FUCHSIA_SYSMEM_COLORSPACE_REC2020 ((fuchsia_sysmem_colorspace_t)7)
#define FUCHSIA_SYSMEM_COLORSPACE_REC2100 ((fuchsia_sysmem_colorspace_t)8)

// Coherency domains. Values match fuchsia.sysmem2.CoherencyDomain.
typedef uint32_t fuchsia_sysmem_coherency_domain_t;
#define FUCHSIA_SYSMEM_COHERENCY_DOMAIN_CPU ((fuchsia_sysmem_coherency_domain_t)0)
#define FUCHSIA_SYSMEM_COHERENCY_DOMAIN_RAM ((fuchsia_sysmem_coherency_domain_t)1)
#define FUCHSIA_SYSMEM_COHERENCY_DOMAIN_INACCESSIBLE ((fuchsia_sysmem_coherency_domain_t)2)

// Flags for fuchsia_sysmem_connection_allocate_buffer.
#define FUCHSIA_SYSMEM_ALLOC_FLAG_PROTECTED ((uint32_t)(1u << 0))
#define FUCHSIA_SYSMEM_ALLOC_FLAG_FOR_CLIENT ((uint32_t)(1u << 2))

typedef struct fuchsia_sysmem_image_plane {
  uint32_t bytes_per_row;
  uint32_t byte_offset;
} fuchsia_sysmem_image_plane_t;

// Constraints on an image format slot (corresponds to
// fuchsia.sysmem2.ImageFormatConstraints).
typedef struct fuchsia_sysmem_image_format_constraints {
  uint32_t image_format;
  bool has_format_modifier;
  uint64_t format_modifier;
  uint32_t width;
  uint32_t height;
  uint32_t plane_count;
  uint32_t bytes_per_row_divisor;
  uint32_t min_bytes_per_row;
  uint32_t pad_for_block_width;
  uint32_t pad_for_block_height;
} fuchsia_sysmem_image_format_constraints_t;

// Option bits for fuchsia_sysmem_buffer_format_constraints_t.options.
typedef uint32_t fuchsia_sysmem_buffer_format_constraint_options_t;
#define FUCHSIA_SYSMEM_BUFFER_FORMAT_CONSTRAINT_OPTIONS_EXTRA_COUNTS \
  ((fuchsia_sysmem_buffer_format_constraint_options_t)(1u << 0))

// Overall constraints on a buffer collection (corresponds to
// fuchsia.sysmem2.BufferCollectionConstraints).
typedef struct fuchsia_sysmem_buffer_format_constraints {
  uint32_t count;
  uint32_t usage;
  bool secure_permitted;
  bool secure_required;
  bool ram_domain_supported;
  bool cpu_domain_supported;
  uint32_t min_size_bytes;
  fuchsia_sysmem_buffer_format_constraint_options_t options;
  // Valid when FUCHSIA_SYSMEM_BUFFER_FORMAT_CONSTRAINT_OPTIONS_EXTRA_COUNTS is set.
  uint32_t max_buffer_count;
  uint32_t min_buffer_count_for_camping;
  uint32_t min_buffer_count_for_dedicated_slack;
  uint32_t min_buffer_count_for_shared_slack;
} fuchsia_sysmem_buffer_format_constraints_t;

// Import and take ownership of a channel connected to fuchsia.sysmem2.Allocator.
zx_status_t fuchsia_sysmem_connection_import(
    zx_handle_t allocator_channel,
    fuchsia_sysmem_connection_t* connection_out);

// Release a sysmem connection. Allocated buffers may outlive the connection.
void fuchsia_sysmem_connection_release(fuchsia_sysmem_connection_t connection);

// Allocate a standalone non-shared sysmem buffer of at least `size` bytes.
// `flags` is a bitmask of FUCHSIA_SYSMEM_ALLOC_FLAG_*.
// On success, caller takes ownership of `*vmo_handle_out`.
zx_status_t fuchsia_sysmem_connection_allocate_buffer(
    fuchsia_sysmem_connection_t connection,
    uint32_t flags,
    uint64_t size,
    zx_handle_t* vmo_handle_out);

// Import a fuchsia.sysmem2.BufferCollectionToken handle into a buffer collection.
// Takes ownership of `token_handle` if valid. If ZX_HANDLE_INVALID, allocates a
// new shared collection token internally and binds it.
zx_status_t fuchsia_sysmem_connection_import_buffer_collection(
    fuchsia_sysmem_connection_t connection,
    zx_handle_t token_handle,
    fuchsia_sysmem_buffer_collection_t* collection_out);

// Release a buffer collection.
void fuchsia_sysmem_buffer_collection_release(
    fuchsia_sysmem_buffer_collection_t collection);

// Create a buffer constraints object.
zx_status_t fuchsia_sysmem_connection_create_buffer_constraints(
    fuchsia_sysmem_connection_t connection,
    const fuchsia_sysmem_buffer_format_constraints_t* buffer_constraints,
    fuchsia_sysmem_buffer_constraints_t* constraints_out);

// Set image format constraints for format slot `index`. Slots must be added in
// sequential order starting at 0, before setting constraints on a collection.
zx_status_t fuchsia_sysmem_buffer_constraints_set_format(
    fuchsia_sysmem_buffer_constraints_t constraints,
    uint32_t index,
    const fuchsia_sysmem_image_format_constraints_t* format_constraints);

// Override the allowable color spaces for format slot `index`.
zx_status_t fuchsia_sysmem_buffer_constraints_set_colorspaces(
    fuchsia_sysmem_buffer_constraints_t constraints,
    uint32_t index,
    uint32_t color_space_count,
    const uint32_t* color_spaces);

// Release a buffer constraints object.
void fuchsia_sysmem_buffer_constraints_release(
    fuchsia_sysmem_buffer_constraints_t constraints);

// Apply constraints to a buffer collection.
zx_status_t fuchsia_sysmem_buffer_collection_set_constraints(
    fuchsia_sysmem_buffer_collection_t collection,
    fuchsia_sysmem_buffer_constraints_t constraints);

// Wait for buffer collection allocation and retrieve negotiated collection info.
zx_status_t fuchsia_sysmem_buffer_collection_get_collection_info(
    fuchsia_sysmem_buffer_collection_t collection,
    fuchsia_sysmem_collection_info_t* collection_info_out);

// Wait for buffer collection allocation and retrieve the VMO handle and usable
// start offset for buffer `index`. Caller takes ownership of `*vmo_handle_out`.
zx_status_t fuchsia_sysmem_buffer_collection_get_buffer_handle(
    fuchsia_sysmem_buffer_collection_t collection,
    uint32_t index,
    zx_handle_t* vmo_handle_out,
    uint32_t* vmo_offset_out);

// Release a collection info object.
void fuchsia_sysmem_collection_info_release(
    fuchsia_sysmem_collection_info_t collection_info);

// Query plane offsets and row strides for an image of `width` x `height`.
// `image_planes_out` must have FUCHSIA_SYSMEM_MAX_IMAGE_PLANES elements.
zx_status_t fuchsia_sysmem_collection_info_get_plane_info_with_size(
    fuchsia_sysmem_collection_info_t collection_info,
    uint32_t width,
    uint32_t height,
    fuchsia_sysmem_image_plane_t* image_planes_out);

// Query negotiated FUCHSIA_SYSMEM_FORMAT_* (or FUCHSIA_SYSMEM_FORMAT_INVALID if
// the collection is not an image).
zx_status_t fuchsia_sysmem_collection_info_get_format(
    fuchsia_sysmem_collection_info_t collection_info,
    uint32_t* format_out);

// Query negotiated pixel format modifier.
zx_status_t fuchsia_sysmem_collection_info_get_format_modifier(
    fuchsia_sysmem_collection_info_t collection_info,
    bool* has_format_modifier_out,
    uint64_t* format_modifier_out);

// Query the first negotiated color space.
zx_status_t fuchsia_sysmem_collection_info_get_color_space(
    fuchsia_sysmem_collection_info_t collection_info,
    uint32_t* color_space_out);

// Query negotiated FUCHSIA_SYSMEM_COHERENCY_DOMAIN_*.
zx_status_t fuchsia_sysmem_collection_info_get_coherency_domain(
    fuchsia_sysmem_collection_info_t collection_info,
    uint32_t* coherency_domain_out);

// Query the number of allocated buffers in the collection.
zx_status_t fuchsia_sysmem_collection_info_get_buffer_count(
    fuchsia_sysmem_collection_info_t collection_info,
    uint32_t* count_out);

// Query whether the allocated buffers are secure/protected.
zx_status_t fuchsia_sysmem_collection_info_get_is_secure(
    fuchsia_sysmem_collection_info_t collection_info,
    bool* is_secure_out);

// Determine which format slot indices in `constraints` match `collection_info`.
zx_status_t fuchsia_sysmem_collection_info_get_format_index(
    fuchsia_sysmem_collection_info_t collection_info,
    fuchsia_sysmem_buffer_constraints_t constraints,
    bool* format_valid_out,
    uint32_t format_valid_count);

#if defined(__cplusplus)
}
#endif

#endif  // FUCHSIA_SYSMEM_H_
