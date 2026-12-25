# Instance, GPU and device

## Why

Before anything can be drawn, the program has to reach the graphics
driver, choose one of the machine's GPUs, and say which capabilities it
intends to use. Vulkan makes each of these an explicit step. Nothing is
on by default: a feature that was not requested here is an error later,
even if the hardware supports it.

## The idea

Four objects, created once at start-up and passed around as one struct
(`Gpu`):

- The **instance** is the connection to the Vulkan *loader*, a library
  that finds the installed drivers and passes our calls on to them. It is
  where the [validation layers](06-validation-as-a-test.md) are switched on.
- The **physical device** is one GPU as the driver describes it. A laptop
  typically has two (integrated and discrete); we choose.
- The **device** is our session with that GPU: the features we enabled
  and the *queues* we may submit work to. A queue is where the GPU takes
  its work from: a list of commands goes in, the GPU carries it out.
- The **allocator** hands out GPU memory for buffers and images. Vulkan
  only offers raw memory blocks; dividing them up is left to the
  application. We use the Vulkan Memory Allocator (VMA) library for that.

## The details

**Loading the functions.** We do not link against the loader
(`vulkan-1.lib` on Windows). The `volk` library opens it at run time and fills in function
pointers: first the global ones, after `vkCreateInstance` the instance
ones, after `vkCreateDevice` the device ones. Device-level pointers skip a
dispatch step inside the loader, which makes every draw call a little
cheaper. `VK_NO_PROTOTYPES` is defined for the whole project so no file
can call the linked functions by accident.

**Version floor.** Everything requires Vulkan 1.4. That removes all
fallbacks: the comforts of modern Vulkan (dynamic rendering,
synchronization2, push descriptors, each explained where it is first used)
can simply be assumed.

**Choosing the GPU.** What not every driver offers comes as an
**extension**, which has a name and must be asked for. A GPU qualifies if it
reports Vulkan 1.4, has the swapchain extension (a *swapchain* is what gets
pictures onto a window, see [Frames and the
swapchain](04-frames-and-swapchain.md)), and has a queue family, a group of
queues of one kind, that can both draw and present to a window. Since part 3
it must also [trace rays](../03-first-rays/01-acceleration-structures.md#in-our-code).
Among those, a discrete GPU beats an integrated one.
`--gpu` overrides: all digits means an index, anything else a
case-insensitive part of the name. Every GPU is logged with the reason if
it was rejected.

**One queue.** One queue family that supports graphics and presentation,
and one queue from it. A second queue could calculate while the first one
draws, but the two would have to wait for each other in the right places. We
have come close to needing it only once, in [The rest of the
frame](../05b-air-fire-water-glass/12-the-rest-of-the-frame.md#what-went-wrong).

**Features.** Requested through a chain of structures hanging off
`VkPhysicalDeviceFeatures2`: one structure per Vulkan version that
introduced features. Step 0 needs `synchronization2` and
`dynamicRendering` (1.3) and `shaderDrawParameters` (1.1, see below).
The code shown further down is today's and has grown since: step 1
added `pushDescriptor` (1.4) and `samplerAnisotropy`, both of which
every Vulkan 1.4 device must support, so asking for them cannot fail.
[Step 2](../02-real-scenes/06-one-table-for-all-textures.md) added what is
needed to reach buffers and textures by address and number, step 3 the
rays.

**Allocator.** VMA needs Vulkan's functions too. Because we load them
through `volk`, it is told not to look for them itself
(`VMA_STATIC_VULKAN_FUNCTIONS=0`, `VMA_DYNAMIC_VULKAN_FUNCTIONS=0`) and is
handed volk's pointers instead.

## In our code

Creating the instance:

{{code: src/base/gpu.cpp#instance}}

Choosing among the GPUs:

{{code: src/base/gpu.cpp#select-device}}

The features the device is created with:

{{code: src/base/gpu.cpp#device-features}}

Handing volk's functions to the allocator:

{{code: src/base/gpu.cpp#allocator}}

## Checking it

    build/debug/vkplay.exe --list-gpus

prints every GPU and the one selected, then exits. Tests: `list_gpus`
(a GPU is selected) and `gpu_not_found` (`--gpu no-such-gpu` exits with
code 1 and names the selector).

## What went wrong

**The [first triangle](03-first-triangle.md) failed validation because of a
feature nobody thought of.** The very first render reported

    vkCreateShaderModule(): SPIR-V Capability DrawParameters was declared,
    but ... shaderDrawParameters ... is not enabled

(SPIR-V is the compiled form in which Vulkan takes shaders.) The triangle's vertex shader uses the vertex index (`SV_VertexID`). The
Slang compiler implements that as `gl_VertexIndex - gl_BaseVertex`, to
match what that name means in Direct3D, and reading the base vertex
needs the draw-parameters capability. The picture was correct anyway on
this driver; only the validation layer objected, which is exactly why
validation errors fail the run. Fix: enable
`VkPhysicalDeviceVulkan11Features::shaderDrawParameters`.

The lesson is general: the shader compiler decides which SPIR-V
capabilities a shader needs, and each capability maps to a device feature
that must be enabled.

## Further reading

- Vulkan specification, chapters "Initialization" and "Devices and Queues"
- volk: <https://github.com/zeux/volk>
- Vulkan Memory Allocator: <https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/>
