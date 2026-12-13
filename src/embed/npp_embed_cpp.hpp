#ifndef NPP_NPP_EMBED_CPP_HPP
#define NPP_NPP_EMBED_CPP_HPP

// Header-only C++17 wrapper for the C embedding API in npp_embed.h.
// Link against the npp_embed library exactly as a C host would; this header
// adds types and lifetime management, not a second runtime.
//
// The C header sits next to this file in the source tree and is installed as
// <include>/npp_embed.h. Both layouts are handled below.

#if defined(__has_include)
#if __has_include("npp_embed.h")
#include "npp_embed.h"
#else
#include "embed/npp_embed.h"
#endif
#else
#include "embed/npp_embed.h"
#endif

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace npp {
    namespace embed {

        // Every failure reported by the C API becomes an Error with the original
        // diagnostic text included in what().
        class Error : public std::runtime_error {
        public:
            using std::runtime_error::runtime_error;
        };

        // The four value kinds that can cross the C boundary. NPP_VOID maps to
        // std::monostate; the other kinds map to the obvious C++ types.
        using Value = std::variant<std::monostate, std::int64_t, double, bool, std::string>;

        namespace detail {

            inline NppValue to_c(const Value& value) {
                NppValue out{};
                if (const auto* i = std::get_if<std::int64_t>(&value)) {
                    out.kind = NPP_I64;
                    out.i = static_cast<long long>(*i);
                } else if (const auto* f = std::get_if<double>(&value)) {
                    out.kind = NPP_F64;
                    out.f = *f;
                } else if (const auto* b = std::get_if<bool>(&value)) {
                    out.kind = NPP_BOOL;
                    out.i = *b ? 1 : 0;
                } else if (const auto* s = std::get_if<std::string>(&value)) {
                    out.kind = NPP_STR;
                    out.s = s->c_str();
                } else {
                    out.kind = NPP_VOID;
                }
                return out;
            }

            inline Value from_c(const NppValue& value) {
                switch (value.kind) {
                case NPP_VOID:
                    return std::monostate{};
                case NPP_I64:
                    return static_cast<std::int64_t>(value.i);
                case NPP_F64:
                    return value.f;
                case NPP_BOOL:
                    return value.i != 0;
                case NPP_STR:
                    return std::string(value.s ? value.s : "");
                default:
                    throw Error("unknown NppValue kind");
                }
            }

            inline std::string current_error(const NppEmbed* vm, const char* fallback) {
                if (!vm)
                    return fallback;
                const char* text = npp_embed_error(vm);
                return (text && *text) ? std::string(text) : std::string(fallback);
            }

            struct State;

            struct HostCallback {
                std::function<Value(const std::vector<Value>&)> fn;
                std::shared_ptr<State> state;
                // A returned string must stay alive while the C adapter copies it.
                std::string scratch;
            };

            struct State {
                // Pointers handed to npp_embed_register must remain stable for the whole
                // lifetime of the VM, including across reload and reentrant registration.
                std::vector<std::unique_ptr<HostCallback>> callbacks;
                std::string host_error;
            };

            inline void record_host_error(const std::shared_ptr<State>& state,
                                          const char* text) noexcept {
                try {
                    if (state)
                        state->host_error = text;
                } catch (...) {
                    // Nothing useful can be done while reporting an out-of-memory error.
                }
            }

            inline NppValue host_trampoline(NppValue* args, int argc, void* user) noexcept {
                auto* callback = static_cast<HostCallback*>(user);
                if (!callback)
                    return NppValue{};

                try {
                    std::vector<Value> values;
                    values.reserve(argc > 0 ? static_cast<std::size_t>(argc) : 0u);
                    for (int i = 0; i < argc; ++i)
                        values.push_back(from_c(args[i]));

                    Value result = callback->fn(values);
                    if (const auto* s = std::get_if<std::string>(&result)) {
                        callback->scratch = *s;
                        NppValue out{};
                        out.kind = NPP_STR;
                        out.s = callback->scratch.c_str();
                        return out;
                    }
                    return to_c(result);
                } catch (const std::exception& e) {
                    record_host_error(callback->state, e.what());
                } catch (...) {
                    record_host_error(callback->state, "unknown exception in host function");
                }
                NppValue out{};
                out.kind = NPP_VOID;
                return out;
            }

        } // namespace detail

        // Owns one NppEmbed*. The handle is allocated in the constructor and freed in
        // the destructor; copy is deleted and move transfers ownership.
        class Vm {
        public:
            Vm() : vm_(npp_embed_new()), state_(std::make_shared<detail::State>()) {
                if (!vm_)
                    throw Error("npp_embed_new failed to allocate a VM");
            }

            ~Vm() {
                reset();
            }

            Vm(const Vm&) = delete;
            Vm& operator=(const Vm&) = delete;

            Vm(Vm&& other) noexcept : vm_(other.vm_), state_(std::move(other.state_)) {
                other.vm_ = nullptr;
            }

            Vm& operator=(Vm&& other) noexcept {
                if (this != &other) {
                    reset();
                    vm_ = other.vm_;
                    state_ = std::move(other.state_);
                    other.vm_ = nullptr;
                }
                return *this;
            }

            // Registers a plain C function. The user pointer is passed through
            // unchanged, just as with npp_embed_register.
            void register_host(const std::string& name, NppNativeFn fn, void* user = nullptr) {
                require_vm();
                check_name(name);
                if (!fn)
                    throw Error("register_host: null function for '" + name + "'");
                npp_embed_register(vm_, name.c_str(), fn, user);
            }

            // Registers any callable taking const std::vector<Value>& and returning a
            // Value. Captures and thrown exceptions are supported; see the handbook.
            template <class F,
                      class = std::enable_if_t<
                          std::is_invocable_r_v<Value, F, const std::vector<Value>&>>>
            void register_host(const std::string& name, F&& fn) {
                require_vm();
                check_name(name);
                auto callback = std::make_unique<detail::HostCallback>();
                callback->fn = std::forward<F>(fn);
                callback->state = state_;
                auto* raw = callback.get();
                state_->callbacks.push_back(std::move(callback));
                npp_embed_register(vm_, name.c_str(), &detail::host_trampoline, raw);
            }

            void load(const std::string& source) {
                require_vm();
                state_->host_error.clear();
                if (npp_embed_load(vm_, source.c_str()) != 0)
                    throw Error("load failed: " + detail::current_error(vm_, "unknown load error"));
            }

            void reload(const std::string& source) {
                require_vm();
                state_->host_error.clear();
                if (npp_embed_reload(vm_, source.c_str()) != 0)
                    throw Error("reload failed: " +
                                detail::current_error(vm_, "unknown reload error"));
            }

            Value call(const std::string& name, const std::vector<Value>& args = {}) {
                require_vm();
                if (args.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                    throw Error("call '" + name + "': too many arguments for the C API");

                state_->host_error.clear();
                std::vector<NppValue> raw;
                raw.reserve(args.size());
                for (const auto& arg : args)
                    raw.push_back(detail::to_c(arg));

                NppValue out{};
                const int status = npp_embed_call(vm_,
                                                  name.c_str(),
                                                  raw.empty() ? nullptr : raw.data(),
                                                  static_cast<int>(raw.size()),
                                                  &out);

                if (status != 0) {
                    std::string message = detail::current_error(vm_, "unknown call error");
                    if (!state_->host_error.empty())
                        message += "; host function: " + state_->host_error;
                    state_->host_error.clear();
                    throw Error("call '" + name + "' failed: " + message);
                }
                if (!state_->host_error.empty()) {
                    const std::string message = std::move(state_->host_error);
                    state_->host_error.clear();
                    throw Error("call '" + name + "' failed in host function: " + message);
                }
                return detail::from_c(out);
            }

            void set_budget(unsigned long long steps) {
                require_vm();
                npp_embed_set_budget(vm_, steps);
            }

            unsigned long long steps() const {
                require_vm();
                return npp_embed_steps(vm_);
            }

            // Diagnostic text still owned by the C VM. It is usually empty: the C API
            // clears the error at the start of every rebuild and every successful call.
            std::string last_error() const {
                require_vm();
                return detail::current_error(vm_, "");
            }

            NppEmbed* native_handle() const noexcept {
                return vm_;
            }

        private:
            void require_vm() const {
                if (!vm_)
                    throw Error("Vm is empty: it was moved from or already released");
            }

            static void check_name(const std::string& name) {
                if (name.empty())
                    throw Error("register_host: empty function name");
            }

            void reset() noexcept {
                if (vm_) {
                    npp_embed_free(vm_);
                    vm_ = nullptr;
                }
                state_.reset();
            }

            NppEmbed* vm_ = nullptr;
            std::shared_ptr<detail::State> state_;
        };

    } // namespace embed
} // namespace npp

#endif // NPP_NPP_EMBED_CPP_HPP
