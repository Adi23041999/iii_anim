workspace "iii_anim"
	configurations { "Release","Debug" }
	location "build"

	files { "src/*.*" }
	files { "src/xmllib/*.*" }
	files { "src/re/*.*" }
	files { "src/re/math/*.*" }
	files { "rwsdk/include/d3d8/*.*" }

project "iii_anim"
	kind "SharedLib"
	language "C++"
	targetname "iii_anim"
	targetdir "bin/%{cfg.buildcfg}"
	targetextension ".asi"
	characterset ("MBCS")
	cppdialect "C++latest"
	linkoptions "/SAFESEH:NO"
	buildoptions { "-std:c++latest", "/permissive" }
	defines { "_CRT_SECURE_NO_WARNINGS", "_CRT_NON_CONFORMING_SWPRINTFS", "_USE_MATH_DEFINES", "RW" }
	--disablewarnings { "4244", "4800", "4305", "4073", "4838", "4996", "4221", "4430", "26812", "26495", "6031" }
	defines { "GTA3", "PLUGIN_SGV_10EN", "PED_SKIN" }

	includedirs {
		"src/re/math",
		"src",
		"$(PLUGIN_SDK_DIR)/plugin_III/",
		"$(PLUGIN_SDK_DIR)/plugin_III/game_III/",
		"$(PLUGIN_SDK_DIR)/plugin_III/game_III/rw",
		"$(PLUGIN_SDK_DIR)/shared/",
		"$(PLUGIN_SDK_DIR)/shared/game/",
	}
		
	libdirs { 
		"$(PLUGIN_SDK_DIR)/output/lib/",
	}
	
	links { "$(PLUGIN_SDK_DIR)/shared/rwd3d9/rwd3d9.lib" }		
	
	debugdir "$(GTA_III_DIR)"
	debugcommand "$(GTA_III_DIR)/gta3.exe"
	postbuildcommands { "copy /y \"$(TargetPath)\" \"$(GTA_III_DIR)\\scripts\\iii_anim.asi\"", }
	--debugdir "D:/Projects/3D/GTA/Liberty City Countryside/GTA 3 UL"
	--debugcommand "D:/Projects/3D/GTA/Liberty City Countryside/GTA 3 UL/gta3.exe"
	--postbuildcommands { "copy /y \"$(TargetPath)\" \"D:\\Projects\\3D\\GTA\\Liberty City Countryside\\GTA 3 UL\\modloader\\skin_and_bones_4.0\"", }

	forceincludes { "common.h" }

	filter "configurations:Debug"
		defines { "DEBUG" }
		flags { staticruntime "On", }
		symbols "On"
		links { "plugin_iii_d" }

	filter "configurations:Release"
		defines { "NDEBUG" }
		optimize "On"
		symbols "On"
		flags { staticruntime "On", }
		links { "plugin_iii" }	
