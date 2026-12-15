#include <vcml.h>
#include <vcml/core/component.h>
#include <vcml/core/peripheral.h>
#include <vcml/core/systemc.h>
#include <vcml/protocols/gpio.h>

constexpr vcml::u64 REG_ON_TIME = 0x00;  // High duration in clock cycles
constexpr vcml::u64 REG_OFF_TIME = 0x04; // Low duration in clock cycles
constexpr vcml::u64 REG_CTRL = 0x08;     // Bit 0: enable PWM output

class pwm_generator : public vcml::peripheral {
private:
  sc_core::sc_event s_ev;

  void update() {
    vcml::u32 cycles = pwm_out.read() ? off_time.get() : on_time.get();
    bool curr_state = pwm_out.read();
    pwm_out = !curr_state;
    s_ev.notify(clock_cycles(cycles));
  }

public:
  vcml::reg<vcml::u32> on_time;
  vcml::reg<vcml::u32> off_time;

  vcml::tlm_target_socket in;
  vcml::gpio_initiator_socket pwm_out;

  explicit pwm_generator(const sc_core::sc_module_name &nm)
      : vcml::peripheral(nm), on_time("on_time", REG_ON_TIME, 0),
        off_time("off_time", REG_OFF_TIME, 0), in("in"), pwm_out("pwm_out") {
    on_time.allow_read_write();
    off_time.allow_read_write();

    SC_METHOD(update);
    sensitive << s_ev;
    dont_initialize();
  }

  virtual ~pwm_generator() = default;
  VCML_KIND(pwm_generator);
};

class pwm_driver : vcml::component {
private:
public:
};
