`timescale 1ns/1ps
// One tick_ce pulse per modeled microsecond. Sample TIM2 inputs every 5 ms.
module firmware_encoder_trace;
    reg clk = 0, reset = 1;
    wire a, b;
    encoder_ab dut(clk, reset, 1'b1, 3'd2, 1'b0, a, b);
    integer us, fd;
    reg [1:0] previous;
    integer count;
    initial begin
        fd = $fopen("encoder-counts.txt", "w");
        count = 0;
        #1 clk = 1; #1 clk = 0;
        reset = 0;
        previous = {a,b};
        for (us = 1; us <= 900000; us = us + 1) begin
            #1 clk = 1; #1 clk = 0;
            if ({a,b} != previous) begin
                case ({previous,a,b})
                    4'b0001, 4'b0111, 4'b1110, 4'b1000: count = count + 1;
                    default: $fatal(1, "Invalid forward quadrature transition");
                endcase
                previous = {a,b};
            end
            if (us % 5000 == 0) $fdisplay(fd, "%0d", count);
        end
        $fclose(fd);
        if (count != 72) $fatal(1, "Unexpected quadrature rate");
        $finish;
    end
endmodule
