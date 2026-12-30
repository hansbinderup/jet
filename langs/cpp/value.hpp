// Runtime values for the C++ runtime. Spliced into jet.hpp by the generator;
// it is also a normal header so that ops.hpp can be edited with full IDE help.
// jet:ide-only:begin
#pragma once
#include "json.hpp"
// jet:ide-only:end
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace jet {
inline namespace JET_RELEASE {

/** Evaluation failed (invalid input, division by zero, index out of range, ...). */
class RuntimeError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

namespace detail {

[[noreturn]] inline void fail(const std::string& msg) { throw RuntimeError(msg); }

/** Missing data in a json access chain (no such key, index out of range, null on the way). `??` catches it. */
class MissingValue : public RuntimeError {
public:
    using RuntimeError::RuntimeError;
};

[[noreturn]] inline void fail_missing(const std::string& msg) { throw MissingValue(msg); }

class Value;

/** A list under construction, or one that an operator returns. */
using List = std::vector<Value>;

/** The elements of a list value, wherever they are kept: how operators read a list. */
struct Items {
    const Value* first = nullptr;
    std::size_t count = 0;

    std::size_t size() const { return count; }
    bool empty() const { return count == 0; }
    const Value* begin() const { return first; }
    const Value* end() const;
    const Value& operator[](std::size_t i) const;
    const Value& front() const { return *first; }
    const Value& back() const;
};

/**
 * A runtime value, in 16 bytes. Records are stored as a list of their fields in declaration order.
 *
 * Strings, lists and json are either borrowed or owned. A borrowed one points into the inputs, the
 * program, or the memory of the evaluation (see Arena), all of which outlive every Value of that
 * evaluation, so copying it is free. An owned one, made by an operator, is counted. The count is a
 * plain integer: an evaluation runs on one thread, and a Value never leaves it.
 */
class Value {
public:
    Value() = default;
    Value(bool b) : tag_(Tag::Bool) { p_.b = b; }
    Value(std::int64_t i) : tag_(Tag::Int) { p_.i = i; }
    Value(double d) : tag_(Tag::Double) { p_.d = d; }
    Value(std::string s) : tag_(Tag::Text), owned_(true) { p_.s = new StringBox(std::move(s)); }
    Value(List l);
    /** An owned json value. */
    explicit Value(Json j) : tag_(Tag::AnyBox), owned_(true) {
        auto root = std::make_shared<const Json>(std::move(j));
        const Json* at = root.get();
        p_.box = new JsonBox(at, std::move(root));
    }

    static Value borrow(const std::string& s) {
        Value v;
        v.tag_ = Tag::Text;
        v.p_.s = &s;
        return v;
    }
    static Value borrow(const Items& xs) {
        Value v;
        v.tag_ = Tag::Array;
        v.p_.l = &xs;
        return v;
    }
    static Value borrow(const Json& j) {
        Value v;
        v.tag_ = Tag::Any;
        v.p_.j = &j;
        return v;
    }

    Value(const Value& o) noexcept : p_(o.p_), tag_(o.tag_), owned_(o.owned_) {
        if (owned_) ++refs();
    }
    Value(Value&& o) noexcept : p_(o.p_), tag_(o.tag_), owned_(o.owned_) {
        o.owned_ = false;
        o.tag_ = Tag::None;
    }
    Value& operator=(Value o) noexcept {
        std::swap(p_, o.p_);
        std::swap(tag_, o.tag_);
        std::swap(owned_, o.owned_);
        return *this;
    }
    ~Value() {
        if (owned_ && --refs() == 0) destroy();
    }

    /** False only for a Value() that nothing was assigned to. */
    bool is_set() const { return tag_ != Tag::None; }
    bool as_bool() const { return p_.b; }
    std::int64_t as_int() const { return p_.i; }
    /** Accepts int too: int values are promoted to double wherever a double is expected. */
    double as_double() const { return tag_ == Tag::Int ? static_cast<double>(p_.i) : p_.d; }
    bool is_int() const { return tag_ == Tag::Int; }
    bool is_string() const { return tag_ == Tag::Text; }
    const std::string& as_string() const { return *p_.s; }
    const Items& as_list() const { return *p_.l; }
    const Json& as_json() const { return tag_ == Tag::Any ? *p_.j : *p_.box->at; }
    /** A part of this json value, without copying it. */
    Value part(const Json& j) const {
        if (tag_ == Tag::Any) return borrow(j);
        Value v;
        v.p_.box = new JsonBox(&j, p_.box->root);
        v.tag_ = Tag::AnyBox;
        v.owned_ = true;
        return v;
    }

private:
    enum class Tag : std::uint8_t { None, Bool, Int, Double, Text, Array, Any, AnyBox };

    // What owned values point at. The first two derive from what they hold, so reading an owned
    // string or list is the same as reading a borrowed one.
    struct StringBox : std::string {
        explicit StringBox(std::string s) : std::string(std::move(s)) {}
        mutable std::size_t refs = 1;
    };
    struct ListBox : Items {
        explicit ListBox(List l);
        List list;
        mutable std::size_t refs = 1;
    };
    struct JsonBox {
        JsonBox(const Json* at_, std::shared_ptr<const Json> root_) : at(at_), root(std::move(root_)) {}
        const Json* at;
        std::shared_ptr<const Json> root;  // what `at` is a part of
        mutable std::size_t refs = 1;
    };
    union Payload {
        bool b;
        std::int64_t i;
        double d;
        const std::string* s;
        const Items* l;
        const Json* j;
        const JsonBox* box;
    };

    Payload p_{};
    Tag tag_ = Tag::None;
    bool owned_ = false;

    std::size_t& refs() const {
        if (tag_ == Tag::Text) return static_cast<const StringBox*>(p_.s)->refs;
        if (tag_ == Tag::Array) return static_cast<const ListBox*>(p_.l)->refs;
        return p_.box->refs;
    }
    void destroy() const {
        if (tag_ == Tag::Text) delete static_cast<const StringBox*>(p_.s);
        else if (tag_ == Tag::Array) delete static_cast<const ListBox*>(p_.l);
        else delete p_.box;
    }
};

inline const Value* Items::end() const { return first + count; }
inline const Value& Items::operator[](std::size_t i) const { return first[i]; }
inline const Value& Items::back() const { return first[count - 1]; }

inline Value::ListBox::ListBox(List l) : list(std::move(l)) {
    first = list.data();
    count = list.size();
}
inline Value::Value(List l) : tag_(Tag::Array), owned_(true) { p_.l = new ListBox(std::move(l)); }

/**
 * Memory for the inputs of one evaluation: handed out piece by piece and given back all at once.
 * Only borrowed and plain values go in, so nothing in it needs a destructor.
 */
class Arena {
public:
    Arena() = default;
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;

    /** A list of n unset values, to be filled in before the evaluation starts. */
    Value* list(std::size_t n, Items*& items) {
        static_assert(alignof(Value) <= alignof(std::max_align_t) && sizeof(Value) % alignof(Items) == 0 && sizeof(Items) % alignof(Value) == 0,
                      "jet: values and lists must fit next to each other");
        std::byte* at = take(sizeof(Items) + n * sizeof(Value));
        auto* values = reinterpret_cast<Value*>(at + sizeof(Items));
        for (std::size_t i = 0; i < n; ++i) new (values + i) Value();
        items = new (at) Items{values, n};
        return values;
    }

    /** Makes the next block big enough for this many lists and values, so that they need only one. */
    void expect(std::size_t lists, std::size_t values) {
        const std::size_t n = lists * sizeof(Items) + values * sizeof(Value);
        if (n > left_) add_block(n);
    }

    /** Keeps a string or json that isn't kept anywhere else, such as those read from JSON text. */
    const std::string& keep(std::string s) { return keep(strings_, std::move(s)); }
    const Json& keep(Json j) { return keep(jsons_, std::move(j)); }

private:
    alignas(std::max_align_t) std::byte first_[1024];  // enough for a small evaluation
    std::byte* at_ = first_;
    std::size_t left_ = sizeof first_;
    std::size_t next_ = 8 * 1024;
    std::vector<std::unique_ptr<std::byte[]>> blocks_;
    // Each vector is twice as big as the one before and never grows, so what is in it stays in place.
    std::vector<std::vector<std::string>> strings_;
    std::vector<std::vector<Json>> jsons_;

    template <class T>
    static const T& keep(std::vector<std::vector<T>>& all, T x) {
        if (all.empty() || all.back().size() == all.back().capacity()) {
            const std::size_t n = all.empty() ? 8 : std::min<std::size_t>(all.back().size() * 2, 1024);
            all.emplace_back().reserve(n);
        }
        return all.back().emplace_back(std::move(x));
    }

    void add_block(std::size_t size) {
        blocks_.emplace_back(new std::byte[size]);
        at_ = blocks_.back().get();
        left_ = size;
    }

    std::byte* take(std::size_t n) {
        if (n > left_) {
            const std::size_t size = std::max(n, next_);
            add_block(size);
            next_ = std::min<std::size_t>(size * 2, 1024 * 1024);
        }
        std::byte* p = at_;
        at_ += n;
        left_ -= n;
        return p;
    }
};

/** An array of n values whose size is known when it is made. Up to `Few` of them need no memory of their own. */
template <class T, std::size_t Few>
class FixedArray {
public:
    explicit FixedArray(std::size_t n) {
        if (n > Few) more_.reset(new T[n]());
        at_ = more_ ? more_.get() : few_;
    }
    FixedArray(const FixedArray&) = delete;
    FixedArray& operator=(const FixedArray&) = delete;
    T& operator[](std::size_t i) const { return at_[i]; }

private:
    T few_[Few]{};
    std::unique_ptr<T[]> more_;
    T* at_;
};

}  // namespace detail
}  // namespace JET_RELEASE
}  // namespace jet
