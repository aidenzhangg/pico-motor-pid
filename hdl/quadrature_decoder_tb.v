// quadrature_decoder_tb.v - Self-checking test for quadrature_decoder.v.
// The A/B signals are generated here; they aren't recorded from the motor.
`timescale 1ns / 1ps
`default_nettype none

module quadrature_decoder_tb;
    reg clk = 0, rst = 1, a = 1, b = 1;    // start with both high: reset must cope
    wire signed [31:0] count;
    wire error;
    wire signed [3:0] small_count;         // a 4-bit copy, to see the count wrap
    wire small_error;

    integer position = 2, expected = 0, errors_seen = 0, failures = 0, i;
    integer seed = 1;

    quadrature_decoder dut (.clk(clk), .rst(rst), .a(a), .b(b), .count(count), .error(error));
    quadrature_decoder #(.WIDTH(4)) small (.clk(clk), .rst(rst), .a(a), .b(b),
                                           .count(small_count), .error(small_error));

    always #5 clk = ~clk;                  // 100 MHz
    always @(posedge clk) if (error) errors_seen = errors_seen + 1;

    // Put the pins at one of the 4 positions, in the forward order.
    task set_pins;
        begin
            case (position & 3)
                0: {a, b} = 2'b00;
                1: {a, b} = 2'b10;
                2: {a, b} = 2'b11;
                3: {a, b} = 2'b01;
            endcase
        end
    endtask

    // Move by some steps, at times that don't line up with the clock.
    task turn(input integer steps);
        integer n, dir;
        begin
            dir = (steps < 0) ? -1 : 1;
            for (n = 0; n != steps; n = n + dir) begin
                position = position + dir;
                expected = expected + dir;
                set_pins;
                #(23 + ($random(seed) & 31));
            end
            #60;                           // let the last edge through the synchroniser
        end
    endtask

    task check(input integer want, input [8*24-1:0] name);
        begin
            if (count !== want) begin
                failures = failures + 1;
                $display("FAIL %0s: count %0d, expected %0d", name, count, want);
            end
        end
    endtask

    initial begin
        $dumpfile("quadrature_decoder.vcd");
        $dumpvars(0, quadrature_decoder_tb);

        #100 @(negedge clk) rst = 0;
        #100 check(0, "after reset");

        turn(40);    check(expected, "forward");
        turn(-100);  check(expected, "reverse past zero");
        for (i = 0; i < 20; i = i + 1) begin turn(1); turn(-1); end
        check(expected, "shaking on one edge");
        for (i = 0; i < 500; i = i + 1) turn(($random(seed) & 1) ? 1 : -1);
        check(expected, "random turns");
        if (small_count !== expected[3:0]) begin
            failures = failures + 1;
            $display("FAIL 4-bit count didn't wrap correctly");
        end
        if (errors_seen != 0) begin
            failures = failures + 1;
            $display("FAIL %0d false errors", errors_seen);
        end

        @(negedge clk) position = position + 2;   // both pins at once
        set_pins;
        #100 check(expected, "invalid jump");
        if (errors_seen != 1) begin
            failures = failures + 1;
            $display("FAIL invalid jump: %0d errors, expected 1", errors_seen);
        end

        @(negedge clk) rst = 1;
        #50 @(negedge clk) rst = 0;
        #100 check(0, "second reset");

        if (failures == 0) $display("PASS quadrature_decoder");
        else $fatal(1, "%0d failures", failures);
        $finish;
    end
endmodule

`default_nettype wire
