// The one translation unit that compiles the VMA implementation.
// volk.h first, so VMA can take its function pointers from volk.
#include <volk.h>

#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>
