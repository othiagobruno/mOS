/*
 * mOS libSystem — Hypervisor.framework (API x86 do hv.h e do hv_vmx.h, macOS 10.10 a 15).
 *
 * O mOS não dá ao processo a extensão de virtualização (VMX/SVM): o kernel não liga VMXON nem guarda VMCS por
 * processo. É o caso de um Mac sem suporte, e a resposta é a dele: sysctl kern.hv_support = 0 (sysctl.c) e
 * HV_UNSUPPORTED em toda chamada que precisaria de uma VM. hv_vm_create falha primeiro; quem segue sem checar
 * recebe HV_UNSUPPORTED de novo e os parâmetros de saída zerados, nunca lixo.
 *
 * hv_tsc_clock é a exceção: no macOS ela lê o relógio do host (a base do TSC do convidado) e funciona sem VM.
 * Aqui é o rdtsc (x86_64) ou o contador virtual do ARM (cntvct_el0) na build arm64 do libSystem.
 *
 * Os nomes seguem o SDK. A build arm64 do libSystem exporta os mesmos nomes; um processo ARM64 que chame a API
 * ARM do framework (hv_vcpu_create com config) recebe o mesmo HV_UNSUPPORTED.
 */
#include "sys.h"

typedef i32 hv_return_t;
typedef u32 hv_vcpuid_t;

#define HV_SUCCESS 0
#define HV_UNSUPPORTED ((hv_return_t)0xfae9400f)

#define NO_VM HV_UNSUPPORTED
#define Z64(p) do { if (p) *(p) = 0; } while (0)

/* ---- capacidades e VM */
hv_return_t hv_capability(u64 cap, u64 *value) { (void)cap; Z64(value); return NO_VM; }
hv_return_t hv_vm_create(u64 flags) { (void)flags; return NO_VM; }
hv_return_t hv_vm_destroy(void) { return NO_VM; }
hv_return_t hv_vm_space_create(u32 *asid) { if (asid) *asid = 0; return NO_VM; }
hv_return_t hv_vm_space_destroy(u32 asid) { (void)asid; return NO_VM; }
hv_return_t hv_vm_map(void *uva, u64 gpa, size_t size, u64 flags) { (void)uva; (void)gpa; (void)size; (void)flags; return NO_VM; }
hv_return_t hv_vm_unmap(u64 gpa, size_t size) { (void)gpa; (void)size; return NO_VM; }
hv_return_t hv_vm_protect(u64 gpa, size_t size, u64 flags) { (void)gpa; (void)size; (void)flags; return NO_VM; }
hv_return_t hv_vm_map_space(u32 asid, void *uva, u64 gpa, size_t size, u64 flags) {
    (void)asid; (void)uva; (void)gpa; (void)size; (void)flags; return NO_VM;
}
hv_return_t hv_vm_unmap_space(u32 asid, u64 gpa, size_t size) { (void)asid; (void)gpa; (void)size; return NO_VM; }
hv_return_t hv_vm_protect_space(u32 asid, u64 gpa, size_t size, u64 flags) { (void)asid; (void)gpa; (void)size; (void)flags; return NO_VM; }
hv_return_t hv_vm_sync_tsc(u64 tsc) { (void)tsc; return NO_VM; }
hv_return_t hv_vm_add_pio_notifier(u16 addr, size_t size, u32 value, u32 port, u32 flags) {
    (void)addr; (void)size; (void)value; (void)port; (void)flags; return NO_VM;
}
hv_return_t hv_vm_remove_pio_notifier(u16 addr, size_t size, u32 value, u32 port, u32 flags) {
    (void)addr; (void)size; (void)value; (void)port; (void)flags; return NO_VM;
}

/* ---- vCPU */
hv_return_t hv_vcpu_create(hv_vcpuid_t *vcpu, u64 flags) { (void)flags; if (vcpu) *vcpu = 0; return NO_VM; }
hv_return_t hv_vcpu_destroy(hv_vcpuid_t vcpu) { (void)vcpu; return NO_VM; }
hv_return_t hv_vcpu_set_space(hv_vcpuid_t vcpu, u32 asid) { (void)vcpu; (void)asid; return NO_VM; }
hv_return_t hv_vcpu_read_register(hv_vcpuid_t vcpu, u32 reg, u64 *value) { (void)vcpu; (void)reg; Z64(value); return NO_VM; }
hv_return_t hv_vcpu_write_register(hv_vcpuid_t vcpu, u32 reg, u64 value) { (void)vcpu; (void)reg; (void)value; return NO_VM; }
hv_return_t hv_vcpu_read_fpstate(hv_vcpuid_t vcpu, void *buffer, size_t size) { (void)vcpu; (void)buffer; (void)size; return NO_VM; }
hv_return_t hv_vcpu_write_fpstate(hv_vcpuid_t vcpu, void *buffer, size_t size) { (void)vcpu; (void)buffer; (void)size; return NO_VM; }
hv_return_t hv_vcpu_enable_native_msr(hv_vcpuid_t vcpu, u32 msr, _Bool on) { (void)vcpu; (void)msr; (void)on; return NO_VM; }
hv_return_t hv_vcpu_enable_managed_msr(hv_vcpuid_t vcpu, u32 msr, _Bool on) { (void)vcpu; (void)msr; (void)on; return NO_VM; }
hv_return_t hv_vcpu_set_msr_access(hv_vcpuid_t vcpu, u32 msr, u32 flags) { (void)vcpu; (void)msr; (void)flags; return NO_VM; }
hv_return_t hv_vcpu_read_msr(hv_vcpuid_t vcpu, u32 msr, u64 *value) { (void)vcpu; (void)msr; Z64(value); return NO_VM; }
hv_return_t hv_vcpu_write_msr(hv_vcpuid_t vcpu, u32 msr, u64 value) { (void)vcpu; (void)msr; (void)value; return NO_VM; }
/* o SDK documenta: "This API has no effect and always returns HV_UNSUPPORTED" desde o 11.0 */
hv_return_t hv_vcpu_flush(hv_vcpuid_t vcpu) { (void)vcpu; return HV_UNSUPPORTED; }
hv_return_t hv_vcpu_invalidate_tlb(hv_vcpuid_t vcpu) { (void)vcpu; return NO_VM; }
hv_return_t hv_vcpu_run(hv_vcpuid_t vcpu) { (void)vcpu; return NO_VM; }
hv_return_t hv_vcpu_run_until(hv_vcpuid_t vcpu, u64 deadline) { (void)vcpu; (void)deadline; return NO_VM; }
hv_return_t hv_vcpu_interrupt(hv_vcpuid_t *vcpus, unsigned count) { (void)vcpus; (void)count; return NO_VM; }
hv_return_t hv_vcpu_get_exec_time(hv_vcpuid_t vcpu, u64 *time) { (void)vcpu; Z64(time); return NO_VM; }
hv_return_t hv_vcpu_get_idle_time(hv_vcpuid_t vcpu, u64 *time) { (void)vcpu; Z64(time); return NO_VM; }

/* relógio do host: funciona sem VM, como no macOS */
u64 hv_tsc_clock(void) {
#if defined(__x86_64__)
    u32 lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((u64)hi << 32) | lo;
#elif defined(__aarch64__)
    u64 v;
    __asm__ volatile("isb; mrs %0, cntvct_el0" : "=r"(v));
    return v;
#else
    return 0;
#endif
}
hv_return_t hv_vcpu_set_tsc_relative(hv_vcpuid_t vcpu, i64 offset) { (void)vcpu; (void)offset; return NO_VM; }
hv_return_t hv_vcpu_vmx_status(hv_vcpuid_t vcpu, u32 *status) { (void)vcpu; if (status) *status = 0; return NO_VM; }

/* ---- LAPIC, IOAPIC e 8259 virtuais (macOS 12+) */
hv_return_t hv_vm_lapic_set_intr(hv_vcpuid_t vcpu, u8 vector, u32 trig) { (void)vcpu; (void)vector; (void)trig; return NO_VM; }
hv_return_t hv_vm_lapic_msi(u64 addr, u64 data) { (void)addr; (void)data; return NO_VM; }
hv_return_t hv_vm_ioapic_assert_irq(int intin) { (void)intin; return NO_VM; }
hv_return_t hv_vm_ioapic_deassert_irq(int intin) { (void)intin; return NO_VM; }
hv_return_t hv_vm_ioapic_pulse_irq(int intin) { (void)intin; return NO_VM; }
hv_return_t hv_vm_ioapic_read(u64 gpa, u32 *data) { (void)gpa; if (data) *data = 0; return NO_VM; }
hv_return_t hv_vm_ioapic_write(u64 gpa, u32 data) { (void)gpa; (void)data; return NO_VM; }
hv_return_t hv_vm_ioapic_get_state(void *state) { (void)state; return NO_VM; }
hv_return_t hv_vm_ioapic_put_state(const void *state) { (void)state; return NO_VM; }
hv_return_t hv_vm_send_ioapic_intr(u64 data) { (void)data; return NO_VM; }
hv_return_t hv_vm_atpic_assert_irq(int irq) { (void)irq; return NO_VM; }
hv_return_t hv_vm_atpic_deassert_irq(int irq) { (void)irq; return NO_VM; }
hv_return_t hv_vm_atpic_port_read(int port, u8 *value) { (void)port; if (value) *value = 0; return NO_VM; }
hv_return_t hv_vm_atpic_port_write(int port, u8 value) { (void)port; (void)value; return NO_VM; }
hv_return_t hv_vm_atpic_get_state(void *state, _Bool primary) { (void)state; (void)primary; return NO_VM; }
hv_return_t hv_vm_atpic_put_state(const void *state, _Bool primary) { (void)state; (void)primary; return NO_VM; }
hv_return_t hv_vm_set_apic_bus_freq(u64 freq) { (void)freq; return NO_VM; }
hv_return_t hv_vcpu_inject_extint(hv_vcpuid_t vcpu) { (void)vcpu; return NO_VM; }
hv_return_t hv_vcpu_apic_read(hv_vcpuid_t vcpu, u32 offset, u32 *data) { (void)vcpu; (void)offset; if (data) *data = 0; return NO_VM; }
hv_return_t hv_vcpu_apic_write(hv_vcpuid_t vcpu, u32 offset, u32 data, _Bool *no_side_effect) {
    (void)vcpu; (void)offset; (void)data; if (no_side_effect) *no_side_effect = 0; return NO_VM;
}
hv_return_t hv_vcpu_apic_get_state(hv_vcpuid_t vcpu, void *state) { (void)vcpu; (void)state; return NO_VM; }
hv_return_t hv_vcpu_apic_put_state(hv_vcpuid_t vcpu, const void *state) { (void)vcpu; (void)state; return NO_VM; }
hv_return_t hv_vcpu_apic_ctrl(hv_vcpuid_t vcpu, u64 ctrls) { (void)vcpu; (void)ctrls; return NO_VM; }
hv_return_t hv_vcpu_apic_trigger_lvt(hv_vcpuid_t vcpu, u32 flavor) { (void)vcpu; (void)flavor; return NO_VM; }
hv_return_t hv_vcpu_apic_lsc_enter_r32(hv_vcpuid_t vcpu, _Bool is_load, u64 rip, unsigned ilen, u16 cs, u32 reg, u64 *uva, unsigned count) {
    (void)vcpu; (void)is_load; (void)rip; (void)ilen; (void)cs; (void)reg; (void)uva; (void)count; return NO_VM;
}
hv_return_t hv_vcpu_apic_lsc_enter_imm32(hv_vcpuid_t vcpu, u64 rip, unsigned ilen, u16 cs, u32 imm32, u64 *uva, unsigned count) {
    (void)vcpu; (void)rip; (void)ilen; (void)cs; (void)imm32; (void)uva; (void)count; return NO_VM;
}
hv_return_t hv_vcpu_apic_lsc_invalidate(hv_vcpuid_t vcpu) { (void)vcpu; return NO_VM; }

/* ---- motivo da saída da VM (macOS 12+): sem vCPU, não há saída para descrever */
hv_return_t hv_vcpu_exit_info(hv_vcpuid_t vcpu, i32 *code) { (void)vcpu; if (code) *code = 0; return NO_VM; }
hv_return_t hv_vcpu_exit_init_ap(hv_vcpuid_t vcpu, _Bool *is_actv, unsigned count) {
    (void)vcpu; for (unsigned i = 0; is_actv && i < count; i++) is_actv[i] = 0; return NO_VM;
}
hv_return_t hv_vcpu_exit_startup_ap(hv_vcpuid_t vcpu, _Bool *is_actv, unsigned count, u64 *ap_rip) {
    (void)vcpu; for (unsigned i = 0; is_actv && i < count; i++) is_actv[i] = 0; Z64(ap_rip); return NO_VM;
}
hv_return_t hv_vcpu_exit_ioapic_eoi(hv_vcpuid_t vcpu, u8 *vec) { (void)vcpu; if (vec) *vec = 0; return NO_VM; }
hv_return_t hv_vcpu_exit_apic_access_read(hv_vcpuid_t vcpu, u32 *value) { (void)vcpu; if (value) *value = 0; return NO_VM; }
hv_return_t hv_vcpu_exit_inject_excp(hv_vcpuid_t vcpu, u8 *vec, _Bool *valid, u32 *code, _Bool *restart) {
    (void)vcpu; if (vec) *vec = 0; if (valid) *valid = 0; if (code) *code = 0; if (restart) *restart = 0; return NO_VM;
}

/* ---- VMX (hv_vmx.h) */
hv_return_t hv_vmx_vcpu_read_vmcs(hv_vcpuid_t vcpu, u32 field, u64 *value) { (void)vcpu; (void)field; Z64(value); return NO_VM; }
hv_return_t hv_vmx_vcpu_write_vmcs(hv_vcpuid_t vcpu, u32 field, u64 value) { (void)vcpu; (void)field; (void)value; return NO_VM; }
hv_return_t hv_vmx_vcpu_get_cap_write_vmcs(hv_vcpuid_t vcpu, u32 field, u64 *allowed_0, u64 *allowed_1) {
    (void)vcpu; (void)field; Z64(allowed_0); Z64(allowed_1); return NO_VM;
}
hv_return_t hv_vmx_vcpu_read_shadow_vmcs(hv_vcpuid_t vcpu, u32 field, u64 *value) { (void)vcpu; (void)field; Z64(value); return NO_VM; }
hv_return_t hv_vmx_vcpu_write_shadow_vmcs(hv_vcpuid_t vcpu, u32 field, u64 value) { (void)vcpu; (void)field; (void)value; return NO_VM; }
hv_return_t hv_vmx_vcpu_set_shadow_access(hv_vcpuid_t vcpu, u32 field, u64 flags) { (void)vcpu; (void)field; (void)flags; return NO_VM; }
hv_return_t hv_vmx_read_capability(u32 field, u64 *value) { (void)field; Z64(value); return NO_VM; }
hv_return_t hv_vmx_get_msr_info(u64 field, u64 *value) { (void)field; Z64(value); return NO_VM; }
hv_return_t hv_vmx_vcpu_set_apic_address(hv_vcpuid_t vcpu, u64 gpa) { (void)vcpu; (void)gpa; return NO_VM; }
hv_return_t hv_vmx_vcpu_set_apic_address_space(hv_vcpuid_t vcpu, u32 asid, u64 gpa) { (void)vcpu; (void)asid; (void)gpa; return NO_VM; }
