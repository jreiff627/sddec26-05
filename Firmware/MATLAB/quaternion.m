clc; clear; close all;

fs = 50;               % sampling frequency
t = 0:1/fs:10;         
N = length(t);







%% Simulated Motion
roll  = deg2rad(10 * sin(2*pi*0.1*t));
pitch = deg2rad(5  * sin(2*pi*0.2*t));
yaw   = deg2rad(15 * sin(2*pi*0.05*t));

quat_out = zeros(N,4);

for k = 1:N
    quat_out(k,:) = eul2quat([yaw(k) pitch(k) roll(k)]);
end

%% Cube definition
[xc, yc, zc] = meshgrid([-0.5 0.5], [-0.5 0.5], [-0.5 0.5]);
cube = [xc(:) yc(:) zc(:)];

%% Create figure layout
figure('Color','w');
tiledlayout(2,2);

% 3D animation panel
nexttile([2 1])
axis equal;
grid on;
xlim([-1 1]); ylim([-1 1]); zlim([-1 1]);
xlabel('X'); ylabel('Y'); zlabel('Z');
view(30,20);
title('3D Orientation');

% Roll plot
nexttile
roll_plot = plot(t, rad2deg(roll), 'r'); hold on;
roll_marker = plot(t(1), rad2deg(roll(1)), 'ko', 'MarkerFaceColor','k');
title('Roll (deg)');
xlabel('Time'); grid on;

% Pitch plot
nexttile
pitch_plot = plot(t, rad2deg(pitch), 'g'); hold on;
pitch_marker = plot(t(1), rad2deg(pitch(1)), 'ko', 'MarkerFaceColor','k');
title('Pitch (deg)');
xlabel('Time'); grid on;

%% Animation loop
for k = 1:N
    
    % Update 3D orientation
    nexttile(1)
    cla;
    R = quat2rotm(quat_out(k,:));
    rotated_cube = (R * cube')';
    
    % Draw cube edges
    plot3(rotated_cube([1 2 4 3 1],1), rotated_cube([1 2 4 3 1],2), rotated_cube([1 2 4 3 1],3),'k','LineWidth',2); hold on;
    plot3(rotated_cube([5 6 8 7 5],1), rotated_cube([5 6 8 7 5],2), rotated_cube([5 6 8 7 5],3),'k','LineWidth',2);
    for i = 1:4
        plot3([rotated_cube(i,1) rotated_cube(i+4,1)], ...
              [rotated_cube(i,2) rotated_cube(i+4,2)], ...
              [rotated_cube(i,3) rotated_cube(i+4,3)], ...
              'k','LineWidth',2);
    end
    
    % Axes arrows
    v_x = (R*[1 0 0]')'; quiver3(0,0,0,v_x(1),v_x(2),v_x(3),1,'r','LineWidth',2)
    v_y = (R*[0 1 0]')'; quiver3(0,0,0,v_y(1),v_y(2),v_y(3),1,'g','LineWidth',2)
    v_z = (R*[0 0 1]')'; quiver3(0,0,0,v_z(1),v_z(2),v_z(3),1,'b','LineWidth',2)
    
    axis equal; grid on;
    xlim([-1 1]); ylim([-1 1]); zlim([-1 1]);
    view(30,20);
    title(sprintf('3D Orientation | t = %.2f s', t(k)));

    % Update roll marker
    set(roll_marker, 'XData', t(k), ...
                     'YData', rad2deg(roll(k)));

    % Update pitch marker
    set(pitch_marker, 'XData', t(k), ...
                      'YData', rad2deg(pitch(k)));

    drawnow;
end