#pragma once

#include <cstdint>
#include <optional>

// A text field that takes a number, as the framework's VR keyboard is told it: the keyboard shows its numeric page.
namespace f4cf::imgui
{
    /**
     * The number a text field takes: whole or with decimals, and its range, which says whether it takes a negative
     * one. A range whose max is not above its min is none: the field takes any number.
     */
    struct NumberField
    {
        // it takes a decimal point; else only a whole number
        bool decimals = true;

        double min = 0.0;
        double max = 0.0;

        bool hasRange() const
        {
            return max > min;
        }

        bool takesNegative() const
        {
            return !hasRange() || min < 0.0;
        }
    };

    void setItemNumberField(const NumberField& number);

    namespace internal
    {
        std::optional<NumberField> numberFieldOf(std::uint32_t field);
    }
}
