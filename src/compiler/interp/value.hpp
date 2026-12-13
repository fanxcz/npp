#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace npp::interp {

    struct Value;
    using Values = std::vector<Value>;

    struct Value {
        enum class Kind { Void, I64, F64, Bool, Str, Array, Slice, Struct, Enum, Ptr };

        Kind kind = Kind::Void;
        std::int64_t i = 0;
        double f = 0;
        bool b = false;
        std::string s;

        std::shared_ptr<Values> items;
        std::size_t offset = 0;
        std::size_t count = 0;
        std::string name;
        std::shared_ptr<Value> payload;
        std::shared_ptr<Value> ref;

        static Value i64(std::int64_t v) {
            Value x;
            x.kind = Kind::I64;
            x.i = v;
            return x;
        }
        static Value f64(double v) {
            Value x;
            x.kind = Kind::F64;
            x.f = v;
            return x;
        }
        static Value boolean(bool v) {
            Value x;
            x.kind = Kind::Bool;
            x.b = v;
            return x;
        }
        static Value str(std::string v) {
            Value x;
            x.kind = Kind::Str;
            x.s = std::move(v);
            return x;
        }
        static Value array(Values v) {
            Value x;
            x.kind = Kind::Array;
            x.items = std::make_shared<Values>(std::move(v));
            return x;
        }
        static Value slice(std::shared_ptr<Values> data, std::size_t at, std::size_t n) {
            Value x;
            x.kind = Kind::Slice;
            x.items = std::move(data);
            x.offset = at;
            x.count = n;
            return x;
        }
        static Value structure(std::string type, Values fields) {
            Value x;
            x.kind = Kind::Struct;
            x.name = std::move(type);
            x.items = std::make_shared<Values>(std::move(fields));
            return x;
        }
        static Value
        enumeration(std::string type, std::string tag, std::shared_ptr<Value> value = nullptr) {
            Value x;
            x.kind = Kind::Enum;
            x.name = std::move(type);
            x.s = std::move(tag);
            x.payload = std::move(value);
            return x;
        }
        static Value pointer(std::shared_ptr<Value> target) {
            Value x;
            x.kind = Kind::Ptr;
            x.ref = std::move(target);
            return x;
        }
        static Value void_() {
            return {};
        }
    };

} // namespace npp::interp
