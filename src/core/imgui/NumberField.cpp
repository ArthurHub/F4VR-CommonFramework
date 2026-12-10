#include "NumberField.h"

#include <imgui.h>

namespace f4cf::imgui
{
    namespace
    {
        /**
         * The number field told in the last ImGui frame: the field that was edited then, in its context, and what it
         * takes. One field is edited at a time, so one is kept.
         */
        class NumberFields
        {
        public:
            static NumberFields& get()
            {
                static NumberFields instance;
                return instance;
            }

            void set(const ImGuiID field, const NumberField& number)
            {
                _context = ImGui::GetCurrentContext();
                _field = field;
                _number = number;
                _frame = ImGui::GetFrameCount();
            }

            std::optional<NumberField> of(const ImGuiID field) const
            {
                const bool told = field != 0 && field == _field && _context == ImGui::GetCurrentContext() && _frame == ImGui::GetFrameCount();
                return told ? std::optional(_number) : std::nullopt;
            }

        private:
            NumberFields() = default;

            const ImGuiContext* _context = nullptr;
            ImGuiID _field = 0;
            NumberField _number;
            int _frame = -1;
        };
    }

    /**
     * Tells the framework's VR keyboard that the last item, an `ImGui::InputText` just called, takes a number: while it is
     * edited the keyboard shows its numeric page, with the point dimmed for a whole number and the minus for a range
     * with no negative. Called after the field in every frame it is drawn; it keeps the field's own filter as it is.
     * Nothing on flat, which has no keyboard of its own.
     */
    void setItemNumberField(const NumberField& number)
    {
        if (ImGui::IsItemActive()) {
            NumberFields::get().set(ImGui::GetItemID(), number);
        }
    }

    namespace internal
    {
        /**
         * The number a field takes, as told in the ImGui frame last built: none for a field not told so in that frame.
         * Read between frames, before the next one begins.
         */
        std::optional<NumberField> numberFieldOf(const std::uint32_t field)
        {
            return NumberFields::get().of(field);
        }
    }
}
