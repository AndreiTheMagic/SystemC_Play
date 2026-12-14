#include <sysc/communication/sc_clock.h>
#include <sysc/kernel/sc_externs.h>
#include <sysc/kernel/sc_module.h>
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

int sc_main(int argc, char **argv) { return 0; }
