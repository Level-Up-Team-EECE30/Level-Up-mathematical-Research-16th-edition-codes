c      = 3e8;
f      = [2.4e9 5e9];          % 2.4 GHz and 5 GHz
lambda = c ./ f;
blue   = [0.38 0.45 0.95];
pink   = [0.88 0.00 0.55];
teal   = [0.10 0.65 0.60];
purple = [0.55 0.35 0.80];
D = 100;
d = linspace(0, D, 500);
figure('Name','Figure 6.2','Color','w'); hold on; grid on;

r24 = sqrt(lambda(1) .* d .* (D-d) ./ D);
r5  = sqrt(lambda(2) .* d .* (D-d) ./ D);

plot(d, r24,     'Color', blue, 'LineWidth', 1.5);
plot(d, r5,      'Color', pink, 'LineWidth', 1.5);
plot(d, 0.6*r24, '--', 'Color', teal,   'LineWidth', 1.2);
plot(d, 0.6*r5,  '--', 'Color', purple, 'LineWidth', 1.2);

xlabel('Distance from transmitter (m)');
ylabel('Radius (m)');
title('Fresnel zone, 100 m link');
legend('2.4 GHz','5 GHz','60% (2.4 GHz)','60% (5 GHz)','Location','north');
