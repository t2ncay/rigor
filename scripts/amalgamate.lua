-- SPDX-License-Identifier: MIT
--
-- Stage the vendorable Rigor header set under build/amalgam/rigor.
-- Run after a build so the generated SPIR-V header exists:
--
--     xmake build
--     xmake lua scripts/amalgamate.lua

function main()
    local root = os.projectdir()
    local src = path.join(root, "build", "shaders", "rigor_shaders_spv.h")
    assert(os.isfile(src), "run `xmake build` first (missing " .. src .. ")")

    local dst = path.join(root, "build", "amalgam", "rigor")
    os.mkdir(dst)

    local headers = {
        "rigor.h",
        "rigor_impl.h",
        "rigor_vk_min.h",
        "rigor_vk_load.h",
    }
    for _, name in ipairs(headers) do
        os.cp(path.join(root, "include", name), dst)
    end
    os.cp(src, dst)
    os.cp(path.join(root, "LICENSE.md"), dst)

    print("Rigor header set staged in " .. dst)
end
