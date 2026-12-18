c      = 3e8;
f      = [2.4e9 5e9];          % 2.4 GHz and 5 GHz
lambda = c ./ f;
blue   = [0.38 0.45 0.95];
pink   = [0.88 0.00 0.55];
teal   = [0.10 0.65 0.60];
purple = [0.55 0.35 0.80];
Pt   = 20;       % transmit power (dBm)
G    = 4;        % total antenna gain Gt + Gr (dBi)
Lobs = 10;       % extra loss of the obstacle (dB)
Sens = -80;      % receiver sensitivity (dBm)

dist = logspace(0, 3, 300);                      % 1 m to 1000 m
FSPL = @(dist, f) 20*log10(dist) + 20*log10(f) + 20*log10(4*pi/c);

P24  = Pt + G - FSPL(dist, f(1));
P5   = Pt + G - FSPL(dist, f(2));

figure('Name','Figure 6.3','Color','w'); hold on; grid on;
semilogx(dist, P24,        'Color', blue,   'LineWidth', 1.5);
semilogx(dist, P5,         'Color', pink,   'LineWidth', 1.5);
semilogx(dist, P24 - Lobs, '--', 'Color', teal,   'LineWidth', 1.2);
semilogx(dist, P5  - Lobs, '--', 'Color', purple, 'LineWidth', 1.2);
yline(Sens, 'r--', 'LineWidth', 1.2);
set(gca, 'XScale', 'log');
xlabel('Distance (m)');
ylabel('Received power (dBm)');
title('Received power');
legend('2.4 GHz','5 GHz','2.4 GHz + obstacle','5 GHz + obstacle','Sensitivity','Location','northeast');
ylim([-100 -10]);
