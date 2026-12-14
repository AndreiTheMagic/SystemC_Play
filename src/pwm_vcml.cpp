#include <vcml.h>

// Memory map for this minimal virtual platform (same pattern used with a RISC-V CPU)
constexpr vcml::u64 PWM_BASE = 0x10000000;
constexpr vcml::u64 PWM_SIZE = 0x1000;

constexpr vcml::u64 REG_ON_TIME  = 0x00; // High duration in clock cycles
constexpr vcml::u64 REG_OFF_TIME = 0x04; // Low duration in clock cycles
constexpr vcml::u64 REG_CTRL     = 0x08; // Bit 0: enable PWM output

// -----------------------------------------------------------------------------
// 1. VCML Peripheral: pwm_generator
//    Inheriting from vcml::peripheral automatically provides:
//      - clk (vcml::clk_target_socket)   : frequency-based clock input
//      - rst (vcml::gpio_target_socket)  : active-high reset input
//      - Register bank + TLM decoding, endianness, logging, CLI inspection
// -----------------------------------------------------------------------------
class pwm_generator : public vcml::peripheral {
private:
    sc_core::sc_event m_ev;

    void schedule_next() {
        m_ev.cancel();

        if ((ctrl & 1u) == 0 || clk.get_hz() == 0) {
            pwm_out = false;
            return;
        }

        vcml::u32 cycles = pwm_out.read() ? on_time.get() : off_time.get();
        if (cycles == 0) {
            // Degenerate 0% or 100% duty cycle: hold static level without looping at 0 time
            pwm_out = (on_time > 0 && off_time == 0);
            return;
        }

        m_ev.notify(clock_cycles(cycles));
    }

    // Event-driven toggle: wakes ONLY on PWM edges, not on every clock cycle
    void update() {
        if ((ctrl & 1u) == 0 || clk.get_hz() == 0) {
            pwm_out = false;
            return;
        }

        bool next_state = !pwm_out.read();
        pwm_out = next_state;
        log_info("pwm_out -> %d at %s", next_state ? 1 : 0,
                 sc_core::sc_time_stamp().to_string().c_str());

        schedule_next();
    }

    void write_on_time(vcml::u32 val) {
        on_time = val;
        log_info("on_time set to %u cycles (%s)", val,
                 clock_cycles(val).to_string().c_str());
        schedule_next();
    }

    void write_off_time(vcml::u32 val) {
        off_time = val;
        log_info("off_time set to %u cycles (%s)", val,
                 clock_cycles(val).to_string().c_str());
        schedule_next();
    }

    void write_ctrl(vcml::u32 val) {
        ctrl = val & 1u;
        log_info("ctrl set to 0x%x (%s)", ctrl.get(),
                 (ctrl & 1u) ? "enabled" : "disabled");
        if ((ctrl & 1u) == 0) {
            m_ev.cancel();
            pwm_out = false;
        } else {
            // Start low for off_time, then go high for on_time (matches pwm_generator.cpp)
            pwm_out = false;
            schedule_next();
        }
    }

public:
    // Memory-mapped registers (also inspectable/configurable via VCML properties)
    vcml::reg<vcml::u32> on_time;
    vcml::reg<vcml::u32> off_time;
    vcml::reg<vcml::u32> ctrl;

    // Generic VCML sockets
    vcml::tlm_target_socket in;       // MMIO register interface from bus
    vcml::gpio_initiator_socket pwm_out; // 1-bit digital PWM output

    SC_HAS_PROCESS(pwm_generator);

    explicit pwm_generator(const sc_core::sc_module_name& nm) :
        vcml::peripheral(nm),
        m_ev("pwm_ev"),
        on_time("on_time", REG_ON_TIME, 0),
        off_time("off_time", REG_OFF_TIME, 0),
        ctrl("ctrl", REG_CTRL, 0),
        in("in"),
        pwm_out("pwm_out") {
        // Configure register access permissions, quantum sync, and write callbacks
        on_time.sync_always();
        on_time.allow_read_write();
        on_time.on_write(&pwm_generator::write_on_time);

        off_time.sync_always();
        off_time.allow_read_write();
        off_time.on_write(&pwm_generator::write_off_time);

        ctrl.sync_always();
        ctrl.allow_read_write();
        ctrl.on_write(&pwm_generator::write_ctrl);

        SC_METHOD(update);
        sensitive << m_ev;
        dont_initialize();
    }

    virtual ~pwm_generator() = default;
    VCML_KIND(pwm_generator);

    // Called automatically when vcml::generic::reset asserts rst
    void reset() override {
        vcml::peripheral::reset();
        m_ev.cancel();
        pwm_out = false;
    }

    // Called automatically whenever the connected vcml::generic::clock changes frequency
    void handle_clock_update(vcml::hz_t oldclk, vcml::hz_t newclk) override {
        vcml::peripheral::handle_clock_update(oldclk, newclk);
        log_info("clock updated: %lu Hz -> %lu Hz (1 cycle = %s)",
                 static_cast<unsigned long>(oldclk),
                 static_cast<unsigned long>(newclk),
                 clock_cycle().to_string().c_str());
        schedule_next();
    }
};

// -----------------------------------------------------------------------------
// 2. Generic TLM Initiator: pwm_driver
//    Simulates what RISC-V bare-metal firmware does at startup: writes the two
//    inputs (on_time, off_time) and enables the peripheral over the TLM bus.
// -----------------------------------------------------------------------------
class pwm_driver : public vcml::component {
private:
    void run() {
        // Wait one delta cycle so reset & clock propagation finish at t = 0
        wait(sc_core::SC_ZERO_TIME);

        log_info("programming PWM peripheral at 0x%lx: on=%u, off=%u",
                 static_cast<unsigned long>(PWM_BASE),
                 init_on_time.get(), init_off_time.get());

        // Write the 2 inputs + enable bit via standard TLM-2.0 bus transactions
        VCML_ERROR_ON(vcml::failed(out.writew<vcml::u32>(PWM_BASE + REG_ON_TIME, init_on_time)),
                      "failed to write on_time");
        VCML_ERROR_ON(vcml::failed(out.writew<vcml::u32>(PWM_BASE + REG_OFF_TIME, init_off_time)),
                      "failed to write off_time");
        VCML_ERROR_ON(vcml::failed(out.writew<vcml::u32>(PWM_BASE + REG_CTRL, 1u)),
                      "failed to enable PWM");

        // Read back registers over TLM to demonstrate MMIO read path
        vcml::u32 rb_on = 0, rb_off = 0;
        out.readw<vcml::u32>(PWM_BASE + REG_ON_TIME, rb_on);
        out.readw<vcml::u32>(PWM_BASE + REG_OFF_TIME, rb_off);
        log_info("readback from PWM registers: on_time=%u, off_time=%u", rb_on, rb_off);

        // Let the PWM run for sim_duration, then cleanly stop the VCML simulation
        wait(sim_duration);
        vcml::request_stop();
    }

public:
    // VCML properties: overridable from CLI via -c sys.driver.init_on_time=20
    vcml::property<vcml::u32> init_on_time;
    vcml::property<vcml::u32> init_off_time;
    vcml::property<sc_core::sc_time> sim_duration;

    vcml::tlm_initiator_socket out;

    SC_HAS_PROCESS(pwm_driver);

    explicit pwm_driver(const sc_core::sc_module_name& nm) :
        vcml::component(nm),
        init_on_time("init_on_time", 12),
        init_off_time("init_off_time", 24),
        sim_duration("sim_duration", sc_core::sc_time(100, sc_core::SC_NS)),
        out("out") {
        SC_THREAD(run);
    }

    virtual ~pwm_driver() = default;
    VCML_KIND(pwm_driver);
};

// -----------------------------------------------------------------------------
// 3. Top-Level Virtual Platform: pwm_system (inherits vcml::system)
//    Demonstrates all standard VCML integration patterns in one place:
//      - generic::clock  -> clk_target_socket (frequency-based clock)
//      - generic::reset  -> gpio_target_socket (system reset)
//      - generic::bus    -> TLM-2.0 address-decoded interconnect
//      - gpio_initiator_socket -> SystemC sc_signal<bool> bridge (for VCD/RTL)
// -----------------------------------------------------------------------------
class pwm_system : public vcml::system {
public:
    vcml::generic::clock clk;
    vcml::generic::reset rst;
    vcml::generic::bus bus;

    pwm_driver driver;
    pwm_generator pwm;

    // Plain SystemC signal bridged to VCML's GPIO socket for VCD tracing
    sc_core::sc_signal<bool> pwm_sig;
    sc_core::sc_trace_file* trace_file;

    explicit pwm_system(const sc_core::sc_module_name& nm) :
        vcml::system(nm),
        clk("clk", 1 * vcml::GHz), // 1 GHz -> 1 cycle = 1 ns (on=12ns, off=24ns)
        rst("rst"),
        bus("bus"),
        driver("driver"),
        pwm("pwm"),
        pwm_sig("pwm_sig"),
        trace_file(nullptr) {
        // 1. Clock distribution (one generic::clock fans out to all components)
        clk.clk.bind(bus.clk);
        clk.clk.bind(driver.clk);
        clk.clk.bind(pwm.clk);

        // 2. Reset distribution (one generic::reset fans out to all components)
        rst.rst.bind(bus.rst);
        rst.rst.bind(driver.rst);
        rst.rst.bind(pwm.rst);

        // 3. TLM-2.0 bus interconnect (initiator -> bus -> memory-mapped peripheral)
        bus.bind(driver.out);
        bus.bind(pwm.in, PWM_BASE, PWM_BASE + PWM_SIZE - 1);

        // 4. Interoperability with plain SystemC: bind VCML GPIO socket to sc_signal<bool>
        pwm.pwm_out.bind(pwm_sig);

        // Optional VCD waveform dump (just like the plain SystemC pwm_generator)
        trace_file = sc_core::sc_create_vcd_trace_file("pwm_vcml");
        sc_core::sc_trace(trace_file, pwm_sig, "pwm_out");
    }

    virtual ~pwm_system() {
        if (trace_file)
            sc_core::sc_close_vcd_trace_file(trace_file);
    }

    VCML_KIND(pwm_system);
};

// Note: libvcml-main provides main(), parses VCML CLI flags (--log-debug,
// --trace-stdout, --list-properties, -c, -f), and then calls sc_main().
int sc_main(int argc, char** argv) {
    pwm_system sys("sys");
    return sys.run();
}
