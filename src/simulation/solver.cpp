#include "solver.h"

#include <Eigen/Core>

using Eigen::Vector3f;

// External Force does not changed.

// Function to calculate the derivative of KineticState
KineticState derivative(const KineticState& state)
{
    return KineticState(state.velocity, state.acceleration, Eigen::Vector3f(0, 0, 0));
}

namespace
{
KineticState shifted(const KineticState& state, const KineticState& derivative, float scale)
{
    KineticState result = state;
    result.position += derivative.position * scale;
    result.velocity += derivative.velocity * scale;
    result.acceleration += derivative.acceleration * scale;
    return result;
}
} // namespace

// Function to perform a single Forward Euler step
KineticState
forward_euler_step([[maybe_unused]] const KineticState& previous, const KineticState& current)
{
    KineticState next = current;
    next.position += current.velocity * time_step;
    next.velocity += current.acceleration * time_step;
    return next;
}

// Function to perform a single Runge-Kutta step
KineticState
runge_kutta_step([[maybe_unused]] const KineticState& previous, const KineticState& current)
{
    const KineticState k1 = derivative(current);
    const KineticState k2 = derivative(shifted(current, k1, 0.5f * time_step));
    const KineticState k3 = derivative(shifted(current, k2, 0.5f * time_step));
    const KineticState k4 = derivative(shifted(current, k3, time_step));
    KineticState       next = current;
    const float        sixth = time_step / 6.0f;
    next.position += sixth * (k1.position + 2.0f * k2.position + 2.0f * k3.position + k4.position);
    next.velocity += sixth * (k1.velocity + 2.0f * k2.velocity + 2.0f * k3.velocity + k4.velocity);
    next.acceleration +=
        sixth * (k1.acceleration + 2.0f * k2.acceleration + 2.0f * k3.acceleration +
                 k4.acceleration);
    return next;
}

// Function to perform a single Backward Euler step
KineticState
backward_euler_step([[maybe_unused]] const KineticState& previous, const KineticState& current)
{
    KineticState next = current;
    next.velocity += current.acceleration * time_step;
    next.position += next.velocity * time_step;
    return next;
}

// Function to perform a single Symplectic Euler step
KineticState symplectic_euler_step(const KineticState& previous, const KineticState& current)
{
    (void)previous;
    KineticState next = current;
    next.velocity += current.acceleration * time_step;
    next.position += next.velocity * time_step;
    return next;
}
