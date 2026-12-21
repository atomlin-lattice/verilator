// DESCRIPTION: Verilator: Verilog Test module
//
// This file ONLY is placed under the Creative Commons Public Domain.
// SPDX-FileCopyrightText: 2026 Andy Tomlin
// SPDX-License-Identifier: CC0-1.0

module t (
    input  logic [16:0]  i_17,
    output logic [16:0]  o_17,
    input  logic [32:0]  i_33,
    output logic [32:0]  o_33,
    input  logic [63:0]  i_64,
    output logic [63:0]  o_64,
    input  logic [64:0]  i_65,
    output logic [64:0]  o_65,
    input  logic [128:0] i_129,
    output logic [128:0] o_129,
    input  logic [255:0] i_256,
    output logic [255:0] o_256
);
    assign o_17  = i_17;
    assign o_33  = i_33;
    assign o_64  = i_64;
    assign o_65  = i_65;
    assign o_129 = i_129;
    assign o_256 = i_256;
endmodule
