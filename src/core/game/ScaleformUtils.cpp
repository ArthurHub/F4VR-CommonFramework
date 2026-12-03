#include <stdexcept>

#include "ScaleformUtils.h"

#include "core/common/CommonUtils.h"

using namespace RE::Scaleform;

/**
 * For more documentation on Scaleform see: https://github.com/rollingrock/Fallout-4-VR-Body/wiki/Development-%E2%80%90-Pipboy-Controls
 */
namespace
{
    /**
     * Get the currently selected index in the list or -1 if none selected.
     */
    int getListSelectedIndex(const GFx::Value* list)
    {
        GFx::Value result;
        if (list->GetMember("selectedIndex", &result)) {
            if (!result.IsUndefined() && result.IsInt()) {
                return result.GetInt();
            }
        }
        return -1;
    }

    /**
     * Execute an operation (moveUp, moveDown, select/press) on a generic Scaleform list element.
     */
    bool invokeOperationOnListElement(GFx::Movie* root, GFx::Value* list, const game::ScaleformListOp op, const char* listPath)
    {
        bool success;
        switch (op) {
        case game::ScaleformListOp::MoveUp:
            success = list->Invoke("moveSelectionUp", nullptr, nullptr, 0);
            logger::debug("Move selection up on list:('{}'), success:({})", listPath, success);
            return success;
        case game::ScaleformListOp::MoveDown:
            success = list->Invoke("moveSelectionDown", nullptr, nullptr, 0);
            logger::debug("Move selection down on list:('{}'), success:({})", listPath, success);
            return success;
        case game::ScaleformListOp::Select:
            const int listSelectedIndex = getListSelectedIndex(list);
            GFx::Value event;
            GFx::Value args[3];
            args[0] = listSelectedIndex < 0 ? "BSScrollingList::listPress" : "BSScrollingList::itemPress";
            args[1] = true;
            args[2] = true;
            root->CreateObject(&event, "flash.events.Event", args, 3);
            success = list->Invoke("dispatchEvent", nullptr, &event, 1);
            logger::debug("Press selection on list:('{}') Index:({}), success:({})", listPath, listSelectedIndex, success);
            return success;
        }
        throw std::invalid_argument("Invalid ScaleformListOp value");
    }
}

namespace f4cf::game
{
    bool getScaleformBool(const GFx::Movie* root, const char* path)
    {
        GFx::Value result;
        return root->GetVariable(&result, path) && result.IsBoolean() && result.GetBoolean();
    }

    std::optional<int> getScaleformInt(const GFx::Movie* root, const char* path)
    {
        GFx::Value result;
        if (!root->GetVariable(&result, path)) {
            return std::nullopt;
        }
        const auto type = result.GetType();
        if (type == GFx::Value::ValueType::kInt) {
            return result.GetInt();
        }
        if (type == GFx::Value::ValueType::kUInt) {
            return result.GetUInt();
        }
        return std::nullopt;
    }

    bool isElementVisible(const GFx::Movie* root, const std::string& path)
    {
        GFx::Value var;
        return root->GetVariable(&var, (path + ".visible").c_str()) && var.IsBoolean() && var.GetBoolean();
    }

    /**
     * Execute an operation (moveUp, moveDown, select/press) on a Scaleform list that can be found by static path.
     */
    bool doOperationOnScaleformList(GFx::Movie* root, const char* listPath, const ScaleformListOp op)
    {
        GFx::Value list;
        if (!root->GetVariable(&list, listPath)) {
            logger::trace("List operation failed on list:('{}'), list not found", listPath);
            return false;
        }
        return invokeOperationOnListElement(root, &list, op, listPath);
    }

    /**
     * Execute an operation (moveUp, moveDown, select/press) on a Scaleform list that is inside a context menu
     * message box. The message box can be found by static path but the list inside is dynamic and found by traversing the hierarchy.
     */
    bool doOperationOnScaleformMessageHolderList(GFx::Movie* root, const char* messageHolderPath, const ScaleformListOp op)
    {
        GFx::Value messageHolder;
        if (!root->GetVariable(&messageHolder, messageHolderPath)) {
            logger::trace("List operation failed on message box list:('{}'), message box not found", messageHolderPath);
            return false;
        }
        return findAndWorkOnScaleformElement(&messageHolder, "List_mc", [root, op, messageHolderPath](GFx::Value& list) {
            invokeOperationOnListElement(root, &list, op, messageHolderPath);
        });
    }

    /**
     * Invoke "ProcessUserEvent" function on the given Scaleform element found by path.
     * Commonly available for general UI interactions.
     */
    void invokeScaleformProcessUserEvent(GFx::Movie* root, const std::string& path, const char* eventName)
    {
        GFx::Value args[2];
        args[0] = eventName;
        args[1] = false;
        GFx::Value result;
        if (!root->Invoke((path + ".ProcessUserEvent").c_str(), &result, args, 2)) {
            logger::warn("Failed to invoke Scaleform ProcessUserEvent '{}' on '{}'", eventName, path.c_str());
        }
        logger::debug("Scaleform ProcessUserEvent invoked with '{}' on '{}'; Result:({})", eventName, path.c_str(), result.IsBoolean() ? result.GetBoolean() : -1);
    }

    /**
     * Invoke "dispatchEvent" function on the given Scaleform element found by path.
     * A framework level events that can be used to trigger code.
     */
    void invokeScaleformDispatchEvent(GFx::Movie* root, const std::string& path, const char* eventName)
    {
        GFx::Value event;
        GFx::Value args[3];
        args[0] = eventName;
        args[1] = true;
        args[2] = true;
        root->CreateObject(&event, "flash.events.Event", args, 3);
        GFx::Value result;
        if (!root->Invoke((path + ".dispatchEvent").c_str(), &result, &event, 1)) {
            logger::warn("Failed to invoke Scaleform dispatchEvent '{}' on '{}'", eventName, path.c_str());
        }
        logger::debug("Scaleform dispatchEvent invoked with '{}' on '{}'; Result:({})", eventName, path.c_str(), result.IsBoolean() ? result.GetBoolean() : -1);
    }

    /**
     * Find an element by name in the Scaleform hierarchy and perform an action on it.
     * Note: all my attempts to return the found element for more common API pattern result in the game crashing. I think
     * there may be an issue with the ref counting, or I'm an idiot.
     */
    bool findAndWorkOnScaleformElement(GFx::Value* elm, const std::string& name, const std::function<void(GFx::Value&)>& doWork)
    {
        if (!elm || elm->IsUndefined() || !elm->IsObject()) {
            return false;
        }

        GFx::Value nameVal;
        if (elm->GetMember("name", &nameVal) && nameVal.IsString()) {
            if (nameVal.GetString() == name) {
                doWork(*elm);
                return true;
            }
        }

        GFx::Value countVal;
        elm->GetMember("numChildren", &countVal);
        const int count = countVal.GetType() == GFx::Value::ValueType::kInt ? countVal.GetInt() : 0;

        for (int i = 0; i < count; ++i) {
            GFx::Value child;
            GFx::Value args[1];
            args[0] = i;
            if (elm->Invoke("getChildAt", &child, args, 1)) {
                if (findAndWorkOnScaleformElement(&child, name, doWork)) {
                    return true; // stop on first match
                }
            }
        }

        return false;
    }

    /**
     * Adds a native function as an AS3 event listener of the target, `target.addEventListener(eventName, handler)`.
     * The movie holds the function for as long as it lives, and Scaleform's count of the handler starts at 1, so a handler
     * that is a static or a member of an object that lives as long as the mod is never deleted by it.
     */
    bool addScaleformEventListener(GFx::Movie* movie, GFx::Value& target, const char* eventName, GFx::FunctionHandler* handler)
    {
        GFx::Value function;
        movie->CreateFunction(&function, handler);
        const GFx::Value args[]{ GFx::Value(eventName), function };
        return target.Invoke("addEventListener", nullptr, args, std::size(args));
    }

    /**
     * A Scaleform number, whichever of its number types it is held as; none for a value of another type.
     */
    std::optional<double> getScaleformNumber(const GFx::Value& value)
    {
        if (value.IsInt()) {
            return value.GetInt();
        }
        if (value.IsUInt()) {
            return value.GetUInt();
        }
        if (value.IsNumber()) {
            return value.GetNumber();
        }
        return std::nullopt;
    }

    /**
     * The position in a list's `entryList` of the entry whose `index` member is the given one, as the game's
     * BSScrollingList entries are told apart: their action follows their `index`, not their position.
     */
    std::optional<std::uint32_t> findScaleformListEntry(const GFx::Value& entries, const std::int32_t index)
    {
        for (std::uint32_t i = 0, size = entries.GetArraySize(); i < size; ++i) {
            GFx::Value entry;
            GFx::Value entryIndex;
            if (entries.GetElement(i, &entry) && entry.IsObject() && entry.GetMember("index", &entryIndex)) {
                const auto number = getScaleformNumber(entryIndex);
                if (number && common::fEqual(static_cast<float>(*number), static_cast<float>(index))) {
                    return i;
                }
            }
        }
        return std::nullopt;
    }

    /**
     * Puts an entry into an AS3 array at the given position, `entries.splice(slot, 0, entry)`. A list shows it after its
     * `InvalidateData()`.
     */
    bool spliceScaleformListEntry(GFx::Value& entries, const std::uint32_t slot, const GFx::Value& entry)
    {
        const GFx::Value args[]{ GFx::Value(static_cast<double>(slot)), GFx::Value(0.0), entry };
        return entries.Invoke("splice", nullptr, args, std::size(args));
    }
}
