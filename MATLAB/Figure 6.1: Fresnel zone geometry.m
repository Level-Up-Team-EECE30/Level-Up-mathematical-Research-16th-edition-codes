%% Wi-Fi Fresnel zone and range simulations (Figures 6.1 - 6.4)
clear; clc; close all;

c      = 3e8;
f      = [2.4e9 5e9];          % 2.4 GHz and 5 GHz
lambda = c ./ f;
blue   = [0.38 0.45 0.95];
pink   = [0.88 0.00 0.55];
teal   = [0.10 0.65 0.60];
purple = [0.55 0.35 0.80];

%% ---------- Figure 6.1: Fresnel zone geometry ----------
D  = 100;  d1 = 50;  d2 = D - d1;
rF = sqrt(lambda(1)*d1*d2/D);          % max radius (used for drawing scale)

figure('Name','Figure 6.1','Color','w');
hold on; axis equal off;
th = linspace(0, 2*pi, 400);
ex = (D/2)*cos(th) + D/2;              % ellipse centred on the link
ey = 0.22*D/2 * sin(th);               % exaggerated height for visibility
fill(ex, ey, [0.80 0.90 0.98], 'EdgeColor', [0.2 0.3 0.7]);
plot([0 D], [0 0], 'k', 'LineWidth', 1.5);                        % line of sight
rectangle('Position',[D*0.37 0 D*0.04 0.22*D/2*1.25], ...
          'FaceColor',[0.4 0.4 0.4], 'EdgeColor','k');            % obstacle
plot(0, 0, '^', 'MarkerFaceColor',[0.95 0.5 0.1], 'MarkerEdgeColor',[0.95 0.5 0.1], 'MarkerSize', 9);
plot(D, 0, '^', 'MarkerFaceColor',[0.1 0.7 0.2], 'MarkerEdgeColor',[0.1 0.7 0.2], 'MarkerSize', 9);
% rF arrow
quiver(D*0.67, 0, 0, 0.22*D/2*0.98, 0, 'Color',[0.2 0.3 0.7], 'MaxHeadSize', 0.5);
text(D*0.69, 0.22*D/4, 'r_F', 'Color',[0.2 0.3 0.7]);
% labels
text(D/2, -1.5, 'direct line of sight', 'HorizontalAlignment','center', 'FontSize', 8);
text(D*0.39, 0.22*D/2*1.25+2, 'Obstacle', 'HorizontalAlignment','center');
text(0, -4, {'Transmitter','(router)'}, 'HorizontalAlignment','center');
text(D, -4, {'Receiver','(user)'},      'HorizontalAlignment','center');
% d1 and d2 arrows
yA = -0.22*D/2 - 5;
annotation_arrow = @(x1,x2) quiver(x1, yA, x2-x1, 0, 0, 'k', 'MaxHeadSize', 0.3);
annotation_arrow(0, d1); annotation_arrow(D, d1);
text(d1/2, yA-2.5, 'd1', 'HorizontalAlignment','center');
text(d1+d2/2, yA-2.5, 'd2', 'HorizontalAlignment','center');
title('Fresnel zone around the direct path (link length D = d1 + d2)');

%% ---------- Figure 6.2: Fresnel radius along a 100 m link ----------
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

%% ---------- Figure 6.3: Received power vs distance ----------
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

%% ---------- Figure 6.4: Usable range per band ----------
% Range = distance where received power hits the sensitivity level
range_fn = @(f, extra) 10.^((Pt + G - extra - Sens - 20*log10(f) - 20*log10(4*pi/c))/20);

R = [range_fn(f(1),0)     range_fn(f(1),Lobs);    % 2.4 GHz: no obstacle, obstacle
     range_fn(f(2),0)     range_fn(f(2),Lobs)];   % 5 GHz

figure('Name','Figure 6.4','Color','w');
b = bar(R, 'grouped');
b(1).FaceColor = blue;  b(2).FaceColor = pink;
set(gca, 'XTickLabel', {'2.4 GHz','5 GHz'});
ylabel('Range (m)');
title('Usable range per band');
legend('No obstacle','10 dB obstacle');
grid on;

fprintf('Range 2.4 GHz: %.0f m (no obstacle), %.0f m (obstacle)\n', R(1,1), R(1,2));
fprintf('Range 5 GHz:   %.0f m (no obstacle), %.0f m (obstacle)\n', R(2,1), R(2,2));
