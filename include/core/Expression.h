// Expression.h - Safe, fast inline algebraic expression evaluator for parameter links

#pragma once

#include <string>

namespace Fractal {

struct AudioFrame;

struct ExprContext {
    const AudioFrame* audio = nullptr;
    float lo = 0.0f;
    float hi = 1.0f;
    float current = 0.0f;
    float iteration = 0.0f;
};

namespace Expression {

bool evaluate(const std::string& expr, const ExprContext& ctx, float& outValue, std::string& outError);
bool validate(const std::string& expr, std::string& outError);

} // namespace Expression
} // namespace Fractal
