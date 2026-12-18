clc; clear; close all;
%% Parameters (you can change these)
f        = 2.4e9;      % Frequency (Hz)
c        = 3e8;        % Speed of light (m/s)
Pt_dBm   = 15;         % Transmit power (dBm)
noise_dBm = -85;       % Noise floor (dBm)
n        = 3.5;        % Path loss exponent (indoor environment)
wallPos  = 5.5;        % Wall position (m)
wallLoss = 15;         % Concrete wall attenuation at 2.4 GHz (dB)
S1       = 6.52;       % Measured speed at 1 m (Mbps)

%% Distance range
d = 1:0.1:10;          % 1 m to 10 m

%% Path loss
lambda = c / f;
PL_1m  = 20*log10(4*pi*1/lambda);        % Free-space loss at 1 m (dB)
PL     = PL_1m + 10*n*log10(d/1);        % Log-distance path loss

% Add wall loss for distances beyond the wall
wall = zeros(size(d));
wall(d >= wallPos) = wallLoss;
PL_total = PL + wall;

%% Received power and SNR
Pr_dBm  = Pt_dBm - PL_total;
SNR_dB  = Pr_dBm - noise_dBm;
SNR_lin = 10.^(SNR_dB/10);

%% Throughput (Shannon-based, scaled so that speed at 1 m = 6.52 Mbps)
raw   = log2(1 + SNR_lin);
speed = S1 * raw / raw(1);               % Mbps

%% Plot
figure;
plot(d, speed, 'b-', 'LineWidth', 2); hold on;
xline(wallPos, 'r--', 'Concrete wall (5.5 m)', ...
      'LineWidth', 1.5, 'LabelVerticalAlignment', 'bottom');
plot(1, S1, 'ko', 'MarkerFaceColor', 'k');
text(1.1, S1, '6.52 Mbps at 1 m');
grid on;
xlabel('Distance (m)');
ylabel('Data transfer speed (Mbps)');
title('2.4 GHz Wi-Fi Speed vs Distance with a Concrete Wall at 5.5 m');
xlim([1 10]);
ylim([0 S1*1.1]);
