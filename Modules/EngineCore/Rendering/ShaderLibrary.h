#pragma once
#include "CoreMinimal.h"
#include "RHI/CompiledShader.h"
#include "Platform/Platform.h"
#include "ShaderLibrary.gen.h"

/** Owns every Shader in the process and the GLSL front-end that produces them.
 *
 *  Shaders are addressed by key: a content-relative path ("/Shaders/Scene.glsl") for shaders that
 *  ship with the codebase, or a UUID string for shaders generated from an asset. Unpackaged builds
 *  preprocess and compile on first use; packaged builds load a cooked library at startup and every
 *  request is a lookup. */
class ShaderLibrary : public Object {
public:
    ARTIFACT_CLASS();
    ShaderLibrary() = delete;

    static constexpr const char* CookedFileName = "ShaderLibrary";

    static void Initialize();
    static void Shutdown();

    static SharedObjectPtr<class Shader> CreateShader(const String& InKey);
    static SharedObjectPtr<class Shader> Find(const String& InKey);

    static bool Reload(const String& InKey, String& OutError);

    static void RegisterSource(const String& InKey, const String& InSource);

    static bool Cook(const String& InOutputDirectory, PlatformType InTargetPlatform);

private:
    static bool CompileForKey(const String& InKey, ShaderAPI InAPI, CompiledShader& OutCompiled, String& OutError);
    static bool LoadCookedLibrary();
    static Array<String> DiscoverCookableShaderKeys();
};
