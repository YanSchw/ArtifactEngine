#include "EditorCamera.h"
#include "Settings/EditorSettings.h"
#include "Window.h"
#include "InputSystem/KeyboardDevice.h"
#include "InputSystem/MouseDevice.h"
#include "InputSystem/MouseCodes.h"
#include <cmath>

static constexpr float s_SpeedStepFactor = 1.25f;
static constexpr float s_DollyStepFactor = 0.25f;
static constexpr float s_PanUnitsPerPixel = 0.002f;
static constexpr float s_MaxLookPixelsPerFrame = 60.0f;
static constexpr float s_ClickMaxSeconds = 0.2f;
static constexpr float s_ClickMaxPixels = 4.0f;
static constexpr float s_OrthoZoomStepFactor = 0.85f;
static constexpr float s_OrthoPanPerPixel = 0.0015f;
static constexpr float s_OrthoMinSize = 0.1f;
static constexpr float s_OrthoMaxSize = 2000.0f;
static constexpr float s_OrthoFarClip = 2000.0f;

EditorCamera::EditorCamera() {
    SetName("EditorCamera");
    SetPosition(Vec3(0.0f, 2.0f, -6.0f));
    m_Pitch = 15.0f;
    m_FlySpeed = EditorSettings::Get().Viewport.DefaultFlySpeed;
    ApplyYawPitch();
}

void EditorCamera::UpdateNavigation(float InDeltaTime, Window& InWindow, bool InViewportHovered) {
    const bool rightDown = InWindow.IsMouseButtonDown((int32_t)MouseCode::Right);
    const bool middleDown = InWindow.IsMouseButtonDown((int32_t)MouseCode::Middle);

    if (m_Mode == NavMode::None && InViewportHovered) {
        if (rightDown && !m_WasRightDown) {
            BeginNavigation(NavMode::Fly, InWindow);
        } else if (middleDown && !m_WasMiddleDown) {
            BeginNavigation(NavMode::Pan, InWindow);
            LockCursor();
        }
    }
    m_WasRightDown = rightDown;
    m_WasMiddleDown = middleDown;

    if (m_Mode == NavMode::None) {
        return;
    }
    if ((m_Mode == NavMode::Fly && !rightDown) || (m_Mode == NavMode::Pan && !middleDown)) {
        CancelNavigation();
        return;
    }

    const Vec2 cursor = InWindow.GetCursorPosition();
    Vec2 cursorDelta = cursor - m_LastCursor;
    m_LastCursor = cursor;

    // Reject implausibly large single-frame cursor jumps.
    if (std::abs(cursorDelta.x) > s_MaxLookPixelsPerFrame ||
        std::abs(cursorDelta.y) > s_MaxLookPixelsPerFrame) {
        cursorDelta = Vec2(0.0f);
    }

    if (m_Mode == NavMode::Fly) {
        UpdateFly(InDeltaTime, cursorDelta);
        m_HeldSeconds += InDeltaTime;
        if (m_ClickPossible && (m_HeldSeconds > s_ClickMaxSeconds || glm::length(cursor - m_PressCursor) > s_ClickMaxPixels)) {
            LockCursor();
        }
    } else {
        UpdatePan(cursorDelta);
    }
}

void EditorCamera::BeginNavigation(NavMode InMode, Window& InWindow) {
    m_Mode = InMode;
    m_NavWindow = &InWindow;
    m_PressCursor = m_LastCursor = InWindow.GetCursorPosition();
    m_PressYaw = m_Yaw;
    m_PressPitch = m_Pitch;
    m_HeldSeconds = 0.0f;
    m_ClickPossible = InMode == NavMode::Fly;
}

void EditorCamera::LockCursor() {
    m_ClickPossible = false;
    if (Window* window = m_NavWindow.Get()) {
        window->SetCursorLocked(true);
        m_LastCursor = window->GetCursorPosition();
    }
}

void EditorCamera::RestorePressAngle() {
    m_Yaw = m_PressYaw;
    m_Pitch = m_PressPitch;
    ApplyYawPitch();
}

void EditorCamera::CancelNavigation() {
    if (Window* window = m_NavWindow.Get()) {
        window->SetCursorLocked(false);
    }
    m_NavWindow = nullptr;
    m_Mode = NavMode::None;
    m_ClickPossible = false;
}

void EditorCamera::UpdateFly(float InDeltaTime, const Vec2& InCursorDelta) {
    const float sensitivity = EditorSettings::Get().Viewport.LookSensitivity;
    m_Yaw += InCursorDelta.x * sensitivity;
    m_Pitch += InCursorDelta.y * sensitivity;
    m_Pitch = glm::clamp(m_Pitch, -89.0f, 89.0f);
    ApplyYawPitch();

    if (MouseDevice* mouse = MouseDevice::Instance()) {
        const float steps = mouse->GetScrollDelta().y;
        if (steps != 0.0f) {
            m_FlySpeed = glm::clamp(m_FlySpeed * std::pow(s_SpeedStepFactor, steps), MinFlySpeed, MaxFlySpeed);
        }
    }

    KeyboardDevice* keyboard = KeyboardDevice::Instance();
    if (!keyboard) {
        return;
    }
    const auto axis = [keyboard](KeyCode InPositive, KeyCode InNegative) {
        return (keyboard->IsPressed(InPositive) ? 1.0f : 0.0f) - (keyboard->IsPressed(InNegative) ? 1.0f : 0.0f);
    };
    Vec3 velocity = GetForwardVector() * axis(KeyCode::W, KeyCode::S)
                  + GetRightVector() * axis(KeyCode::D, KeyCode::A)
                  + VecUtils::Up * axis(KeyCode::E, KeyCode::Q);
    if (glm::length(velocity) > 1.0f) {
        velocity = glm::normalize(velocity);
    }
    AddWorldOffset(velocity * m_FlySpeed * InDeltaTime);
}

void EditorCamera::UpdatePan(const Vec2& InCursorDelta) {
    const float unitsPerPixel = IsOrthographicView() ? GetOrthographicSize() * s_OrthoPanPerPixel
                                                     : m_FlySpeed * s_PanUnitsPerPixel;
    AddWorldOffset((GetRightVector() * InCursorDelta.x - GetUpVector() * InCursorDelta.y) * unitsPerPixel);
}

void EditorCamera::Dolly(float InSteps) {
    if (IsOrthographicView()) {
        SetOrthographicSize(glm::clamp(GetOrthographicSize() * std::pow(s_OrthoZoomStepFactor, InSteps),
                                       s_OrthoMinSize, s_OrthoMaxSize));
        return;
    }
    AddWorldOffset(GetForwardVector() * InSteps * m_FlySpeed * s_DollyStepFactor);
}

void EditorCamera::SetOrthographicView(bool InOrthographic) {
    if (InOrthographic) {
        SetOrthographic(GetOrthographicSize(), 0.01f, s_OrthoFarClip);
    } else {
        SetProjectionType(ProjectionType::Perspective);
    }
}

void EditorCamera::ApplyYawPitch() {
    SetRotation(glm::angleAxis(glm::radians(m_Yaw), VecUtils::Up) *
                glm::angleAxis(glm::radians(m_Pitch), Vec3(1.0f, 0.0f, 0.0f)));
}
