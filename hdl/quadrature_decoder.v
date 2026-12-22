// quadrature_decoder.v - Counts a quadrature encoder's edges in hardware.
// Does the same job as firmware/encoder.c: +1 or -1 on every edge of A or B.

`default_nettype none

module quadrature_decoder #(
    parameter WIDTH = 32
) (
    input  wire                    clk,
    input  wire                    rst,       // synchronous, active high
    input  wire                    a,         // straight from the encoder
    input  wire                    b,
    output reg  signed [WIDTH-1:0] count,
    output reg                     error      // high for 1 clock: both pins changed at once
);

    // A and B can change at any moment, even right on a clock edge, which can
    // leave a flip-flop undecided for a while ("metastable"). Passing them
    // through two flip-flops gives the first one a whole clock to settle.
    reg [1:0] a_sync, b_sync;
    reg [1:0] old;                 // {A, B} one clock ago
    reg [1:0] warmup;              // ignore the first clocks after a reset

    wire [1:0] now = {a_sync[1], b_sync[1]};
    wire       ready = (warmup == 2'd3);

    always @(posedge clk) begin
        // These keep running during reset, so they hold the real pin state.
        a_sync <= {a_sync[0], a};
        b_sync <= {b_sync[0], b};
        old    <= now;

        error <= 1'b0;
        if (rst) begin
            count  <= {WIDTH{1'b0}};
            warmup <= 2'd0;
        end else if (!ready) begin
            warmup <= warmup + 2'd1;
        end else begin
            case ({old, now})
                // Forward: 00 -> 10 -> 11 -> 01 -> 00
                4'b00_10, 4'b10_11, 4'b11_01, 4'b01_00: count <= count + 1'b1;
                // Reverse: the same steps backwards
                4'b10_00, 4'b11_10, 4'b01_11, 4'b00_01: count <= count - 1'b1;
                // No change
                4'b00_00, 4'b01_01, 4'b10_10, 4'b11_11: ;
                // Both changed: a step was missed, so the direction is unknown
                default: error <= 1'b1;
            endcase
        end
    end

endmodule

`default_nettype wire
