#include <cstdio>
#include <sysc/communication/sc_clock.h>
#include <sysc/communication/sc_signal.h>
#include <sysc/kernel/sc_externs.h>
#include <sysc/kernel/sc_module.h>
#include <sysc/kernel/sc_simcontext.h>
#include <sysc/tracing/sc_trace.h>
#include <systemc.h>

using namespace sc_core;

SC_MODULE(PWMGen) {
  sc_in<bool> clk{"clk"};
  sc_in<int> on_time{"on_time"};
  sc_in<int> off_time{"on_time"};

  sc_out<bool> pwm_sig{"pwm_sig"};

  SC_CTOR(PWMGen) { SC_THREAD(pwm_generate); }

  void pwm_generate() {
    wait(off_time);
    pwm_sig = 1;
    wait(on_time);
    pwm_sig = 0;
  }
};

int sc_main(int argc, char **argv) {
  sc_signal<int> on_t;
  sc_signal<int> off_t;
  sc_signal<bool> pwm_sig;

  on_t.write(12);
  off_t.write(24);

  PWMGen pwm_gen("pwm_gen");
  pwm_gen.on_time(on_t);
  pwm_gen.off_time(off_t);
  pwm_gen.pwm_sig(pwm_sig);

  sc_trace_file *tf = sc_create_vcd_trace_file("pwm_wave"); // wavefor
  sc_trace(tf, pwm_sig, "pwm_out");
  sc_start(100, SC_NS);

  sc_close_vcd_trace_file(tf);

  return 0;
}
