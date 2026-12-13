use cranelift::prelude::*;
use cranelift_codegen::ir::InstBuilder;
use cranelift_frontend::{FunctionBuilder, FunctionBuilderContext};
use cranelift_jit::{JITBuilder, JITModule};
use cranelift_module::{Linkage, Module};
use std::os::raw::c_void;

const OP_ADD: i32 = 1;
const OP_SUB: i32 = 2;
const OP_MUL: i32 = 3;
const OP_DIV: i32 = 4;
const OP_EQ: i32 = 5;
const OP_LT: i32 = 6;

/// Compiles `fn(a: i64, b: i64) -> i64` with a single binary operation in the
/// return expression. The operation codes match npp::jit::BinaryOp in C++.
/// Returns null on failure or for an unknown code. The pointer stays valid for
/// the process lifetime.
#[no_mangle]
pub extern "C" fn npp_jit_compile_binary(op: i32) -> *mut c_void {
    let is_supported = matches!(
        op,
        OP_ADD | OP_SUB | OP_MUL | OP_DIV | OP_EQ | OP_LT
    );
    if !is_supported {
        return std::ptr::null_mut();
    }

    let builder = match JITBuilder::new(cranelift_module::default_libcall_names()) {
        Ok(b) => b,
        Err(_) => return std::ptr::null_mut(),
    };
    let mut module = JITModule::new(builder);
    let call_conv = module.target_config().default_call_conv;

    let mut signature = Signature::new(call_conv);
    signature.params.push(AbiParam::new(types::I64));
    signature.params.push(AbiParam::new(types::I64));
    signature.returns.push(AbiParam::new(types::I64));

    let name = format!("npp_jit_binary_{}", op);
    let func_id = match module.declare_function(&name, Linkage::Export, &signature) {
        Ok(id) => id,
        Err(_) => return std::ptr::null_mut(),
    };

    let mut ctx = module.make_context();
    ctx.func.signature = signature;
    let mut fb_ctx = FunctionBuilderContext::new();
    {
        let mut fb = FunctionBuilder::new(&mut ctx.func, &mut fb_ctx);
        let block = fb.create_block();
        fb.switch_to_block(block);
        fb.append_block_params_for_function_params(block);
        let a = fb.block_params(block)[0];
        let b = fb.block_params(block)[1];

        let result = match op {
            OP_ADD => fb.ins().iadd(a, b),
            OP_SUB => fb.ins().isub(a, b),
            OP_MUL => fb.ins().imul(a, b),
            OP_EQ => {
                let cmp = fb.ins().icmp(IntCC::Equal, a, b);
                fb.ins().uextend(types::I64, cmp)
            }
            OP_LT => {
                let cmp = fb.ins().icmp(IntCC::SignedLessThan, a, b);
                fb.ins().uextend(types::I64, cmp)
            }
            OP_DIV => {
                // sdiv traps on a zero divisor; the VM reports a bounded
                // diagnostic instead, so keep the JIT path trap-free.
                let zero_case = fb.create_block();
                let nonzero_case = fb.create_block();
                let is_zero = fb.ins().icmp_imm_s(IntCC::Equal, b, 0);
                fb.ins().brif(is_zero, zero_case, &[], nonzero_case, &[]);
                fb.seal_block(zero_case);
                fb.seal_block(nonzero_case);
                fb.switch_to_block(zero_case);
                let zero = fb.ins().iconst(types::I64, 0);
                fb.ins().return_(&[zero]);
                fb.switch_to_block(nonzero_case);
                fb.ins().sdiv(a, b)
            }
            _ => return std::ptr::null_mut(),
        };

        // For DIV we are still in nonzero_case; zero_case already returned.
        fb.ins().return_(&[result]);
        fb.seal_all_blocks();
        fb.finalize(module.isa().frontend_config());
    }

    if module.define_function(func_id, &mut ctx).is_err() {
        return std::ptr::null_mut();
    }
    if module.finalize_definitions().is_err() {
        return std::ptr::null_mut();
    }
    module.get_finalized_function(func_id) as *mut c_void
}

/// Original entry point kept for callers compiled against the first adapter.
#[no_mangle]
pub extern "C" fn npp_jit_compile_add() -> *mut c_void {
    npp_jit_compile_binary(OP_ADD)
}
