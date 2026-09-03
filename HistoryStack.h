#pragma once
#include <vector>

template <typename T>
class HistoryStack {
private:
    std::vector<T> undo_stack;
    std::vector<T> redo_stack;
    size_t max_history_size = 50;

public:
    HistoryStack() = default;
    ~HistoryStack() = default;

    void clear() {
        undo_stack.clear();
        redo_stack.clear();
    }

    // Сохранить старое стабильное состояние в историю отмены
    void push(const T& old_stable_state) {
        // Не добавляем состояние, если оно совпадает с текущим верхом стека
        if (!undo_stack.empty() && undo_stack.back() == old_stable_state) {
            return;
        }
        undo_stack.push_back(old_stable_state);
        redo_stack.clear(); // Новое действие очищает Redo-историю

        if (undo_stack.size() > max_history_size) {
            undo_stack.erase(undo_stack.begin()); // Удаляем самый старый элемент
        }
    }

    bool canUndo() const {
        return !undo_stack.empty();
    }

    bool canRedo() const {
        return !redo_stack.empty();
    }

    // Откат назад (Undo)
    T undo(const T& current_state) {
        if (!canUndo()) return current_state;

        T target_state = undo_stack.back();
        undo_stack.pop_back();
        redo_stack.push_back(current_state); // Сохраняем текущее отменяемое состояние для повтора

        return target_state;
    }

    // Вперед (Redo)
    T redo(const T& current_state) {
        if (!canRedo()) return current_state;

        T target_state = redo_stack.back();
        redo_stack.pop_back();
        undo_stack.push_back(current_state); // Возвращаем текущее состояние в историю отмены

        return target_state;
    }
};
