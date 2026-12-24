#!/usr/bin/env python3
"""Source-level self-check for the guarded GLFW 3.4.1 shim (Round 7).

The GLFW 3.4.1 build ({TESSEL_GLFW_341}) must provide the mandatory IME/
preedit ABI required by LWJGL 3.4.1 (Minecraft 26.1) and real GLFWVulkan
wrappers backed by the existing SDL3 Vulkan/headless WSI bridge (Minecraft
26.2), while the legacy 3.2.2 and extended 3.4.0 build paths stay unchanged.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def main() -> int:
    glfw_src = (ROOT / "native/src/glfw_shim.c").read_text()

    # Opt-in guard keeps libglfw322.so and libglfw340.so builds unchanged.
    assert "#if defined(TESSEL_GLFW_341) && !defined(TESSEL_GLFW_EXTENDED)" in glfw_src
    assert "#define TESSEL_GLFW_EXTENDED" in glfw_src

    # Version reported by the 3.4.1 build.
    ver_pos = glfw_src.find("void glfwGetVersion(")
    assert ver_pos >= 0
    ver_end = glfw_src.find("glfwGetVersionString(void)", ver_pos)
    assert ver_end > ver_pos
    ver_block = glfw_src[ver_pos:ver_end]
    assert "TESSEL_GLFW_341" in ver_block
    assert "*rev = 1;" in ver_block
    assert '"3.4.1 PS4 Tessel"' in glfw_src

    # GLFW 3.4.1 IME/preedit ABI symbols and constants.
    for sym in (
        "GLFW_IME",
        "GLFW_MANAGE_PREEDIT_CANDIDATE",
        "glfwSetPreeditCallback",
        "glfwSetIMEStatusCallback",
        "glfwSetPreeditCandidateCallback",
        "glfwGetPreeditCursorRectangle",
        "glfwSetPreeditCursorRectangle",
        "glfwResetPreeditText",
        "glfwGetPreeditCandidate",
    ):
        assert sym in glfw_src, f"missing {sym}"
    assert "0x33007" in glfw_src
    assert "0x50004" in glfw_src

    # Per-window GLFW_IME input mode is independent of SDL text-input state.
    assert "case GLFW_IME: return w->ime;" in glfw_src
    assert "if (mode == GLFW_IME)" in glfw_src
    assert "if (w->ime != enabled)" in glfw_src
    assert "if (w->ime_status_cb) w->ime_status_cb((GLFWwindow *)w);" in glfw_src

    # Stage B real GLFWVulkan wrappers behind the 3.4.1 guard, using the
    # existing SDL3 Vulkan bridge rather than the legacy stubs.
    vulkan_pos = glfw_src.find("/* ---- GLFWVulkan (Stage B, GLFW 3.4.1) ----")
    assert vulkan_pos >= 0
    branch_else = glfw_src.find("#else", vulkan_pos)
    assert branch_else > vulkan_pos
    vk341 = glfw_src[vulkan_pos:branch_else]
    for needed in (
        "SDL_Vulkan_LoadLibrary",
        "SDL_Vulkan_GetVkGetInstanceProcAddr",
        "SDL_Vulkan_GetInstanceExtensions",
        "SDL_Vulkan_GetPresentationSupport",
        "SDL_Vulkan_CreateSurface",
        "glfwVulkanSupported",
        "glfwGetRequiredInstanceExtensions",
        "glfwGetInstanceProcAddress",
        "glfwGetPhysicalDevicePresentationSupport",
        "glfwCreateWindowSurface",
    ):
        assert needed in vk341, f"missing Stage B Vulkan part: {needed}"
    assert "g_vk_loader_override" in glfw_src
    assert "void glfwInitVulkanLoader(void *loader)" in glfw_src
    # Real wrapper must forward, not stub out to FALSE/NULL.
    assert "return glfw_vk_bridge_gipa() ? GLFW_TRUE : GLFW_FALSE;" in vk341
    assert "typedef GLFWvkproc (*GipaFn)(void *, const char *);" in vk341
    assert "sdl.SDL_Vulkan_CreateSurface(w->sdl, instance, allocator, surface);" in vk341

    legacy = glfw_src[branch_else:]
    assert "int glfwVulkanSupported(void) { return GLFW_FALSE; }" in legacy
    assert "return VK_ERROR_INITIALIZATION_FAILED;" in legacy

    # Confirmed I-beam/Touchpad IME trigger paths remain present.
    assert "I-beam field click -> SDL_StartTextInput" in glfw_src
    assert "SDL_StartTextInput(w->sdl)" in glfw_src
    print("native_glfw341_test OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
