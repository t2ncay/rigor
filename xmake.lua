set_project("rigor")
set_version("0.1.0")
set_languages("c99")
add_rules("mode.debug", "mode.release")

local vk_sdk = os.getenv("VULKAN_SDK") or (os.getenv("USERPROFILE") .. "\\scoop\\apps\\vulkan\\current")

local function find_glslc()
	local candidates = {
		"glslc",
		"glslc.exe",
		path.join(vk_sdk, "Bin", "glslc.exe"),
		"C:\\msys64\\mingw64\\bin\\glslc.exe",
	}
	for _, bin in ipairs(candidates) do
		if os.isfile(bin) then
			return bin
		end
	end
	return "glslc"
end

target("rigor")
set_kind("static")
add_includedirs("include", "build/shaders", { public = true })

if is_plat("windows") then
	add_includedirs(path.join(vk_sdk, "Include"), { public = true })
	add_linkdirs(path.join(vk_sdk, "Lib"), { public = true })
elseif is_plat("mingw") then
	add_includedirs("C:\\msys64\\mingw64\\include", { public = true })
	add_linkdirs("C:\\msys64\\mingw64\\bin", { public = true })
end

add_files("src/*.c")
add_syslinks("vulkan-1")

before_build(function(target)
	local root = os.projectdir()
	local out_dir = path.join(root, "build", "shaders")
	os.mkdir(out_dir)

	-- Each kernel is built in two variants: a strict IEEE-754 one (deterministic)
	-- and a fast one (-DRIGOR_FAST: FLTZ + FMA permitted, not bit-exact).
	local shaders = {
		{ name = "kVecAddDetSpv", file = "vec_add_det.comp", fast = false },
		{ name = "kMatmulF32DetSpv", file = "matmul_f32_det.comp", fast = false },
		{ name = "kVecAddFastSpv", file = "vec_add_det.comp", fast = true },
		{ name = "kMatmulF32FastSpv", file = "matmul_f32_det.comp", fast = true },
	}

	local glslc = find_glslc()
	local header_lines = { "#ifndef RIGOR_SHADERS_SPV_H", "#define RIGOR_SHADERS_SPV_H", "#include <stdint.h>\n" }

	for _, s in ipairs(shaders) do
		local comp = path.join(root, "shaders", s.file)
		local spv = path.join(out_dir, s.name .. ".spv")
		assert(os.isfile(comp), "Shader file not found: " .. comp)
		local glslc_args = { "--target-env=vulkan1.2", "-O0" }
		if s.fast then
			glslc_args[#glslc_args + 1] = "-DRIGOR_FAST"
		end
		glslc_args[#glslc_args + 1] = comp
		glslc_args[#glslc_args + 1] = "-o"
		glslc_args[#glslc_args + 1] = spv
		os.vrunv(glslc, glslc_args)

		local data = io.readfile(spv, { encoding = "binary" })
		local words = {}
		local u32 = {}
		for i = 1, #data, 4 do
			local b1, b2, b3, b4 = data:byte(i, i + 3)
			local word = b1 + (b2 * 256) + (b3 * 65536) + (b4 * 16777216)
			u32[#u32 + 1] = word
			words[#words + 1] = string.format("0x%08x", word)
		end

		-- Guard both variants. Strict shaders must carry all three float-control
		-- execution modes (the GLSL intrinsics can be silently dropped by some
		-- toolchains); fast shaders must carry none of them.
		local strict_modes = {
			[4459] = "DenormPreserve",
			[4461] = "SignedZeroInfNanPreserve",
			[4462] = "RoundingModeRTE",
		}
		local found_modes = {}
		local i = 6 -- skip the 5-word SPIR-V header
		while i <= #u32 do
			local opcode = u32[i] & 0xffff
			local wc = u32[i] >> 16
			if wc == 0 then
				break
			end
			if opcode == 16 and wc == 4 then -- OpExecutionMode
				found_modes[u32[i + 2]] = true
			end
			i = i + wc
		end
		if s.fast then
			for mode, name in pairs(strict_modes) do
				assert(not found_modes[mode], string.format(
					"Fast shader '%s' unexpectedly contains strict execution mode " ..
					"%s (%d).", s.file, name, mode))
			end
		else
			for mode, name in pairs(strict_modes) do
				assert(found_modes[mode], string.format(
					"Shader '%s' is missing required execution mode %s (%d). " ..
					"IEEE-754 determinism would not be guaranteed.", s.file, name, mode))
			end
		end

		header_lines[#header_lines + 1] =
			string.format("static const uint32_t %s[] = {\n    %s\n};\n", s.name, table.concat(words, ", "))
	end

	header_lines[#header_lines + 1] = "#endif /* RIGOR_SHADERS_SPV_H */"
	io.writefile(path.join(out_dir, "rigor_shaders_spv.h"), table.concat(header_lines, "\n"))
end)

target("test_hello_gpu")
set_kind("binary")
add_deps("rigor")
add_files("tests/test_hello_gpu.c")
add_syslinks("vulkan-1")
