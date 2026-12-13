#ifndef NPP_GODOT_HPP
#define NPP_GODOT_HPP

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

#include "npp_embed.h"

using namespace godot;

// A RefCounted wrapper so GDScript can load N++ source, set a step budget and
// call script functions. Each instance owns one embedded VM.
class NppScript : public RefCounted {
    GDCLASS(NppScript, RefCounted)

protected:
    static void _bind_methods();

public:
    NppScript();
    ~NppScript() override;

    Error load_script(const String& p_source);
    Variant call_function(const StringName& p_name, const Array& p_args);
    void set_budget(int64_t p_steps);
    int64_t steps() const;
    String last_error() const;

private:
    NppEmbed* vm = nullptr;
};

#endif
