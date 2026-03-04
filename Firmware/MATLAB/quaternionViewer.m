%% Quaternion IMU Visualization Script
clc; clear; close all;

%% Simulation parameters
dt = 0.01;
T  = 10;
t  = 0:dt:T;

%% Simulated IMU Inputs
gyro = zeros(length(t),3);

% Yaw rotation
gyro(:,3) = deg2rad(45);

% Roll oscillation
gyro(:,1) = deg2rad(30)*sin(0.5*t);

% World gravity
g_world = [0 0 -1]';

%% Initial quaternion [w x y z]
q = [1 0 0 0]';

% Storage
q_history = zeros(length(t),4);

%% Visualization setup
figure('Position',[100 100 1200 500]);

subplot(1,2,1)
axis equal
grid on
view(3)
xlim([-1.5 1.5]); ylim([-1.5 1.5]); zlim([-1.5 1.5]);
xlabel('X'); ylabel('Y'); zlabel('Z');
title('3D Orientation')
hold on

subplot(1,2,2)
title('Quaternion Components')
xlabel('Time (s)')
ylabel('Value')
hold on
grid on

%% Main loop
for k = 1:length(t)

    omega = gyro(k,:)';

    % --- Gyro integration ---
    Omega = [ 0        -omega(1) -omega(2) -omega(3);
              omega(1)   0        omega(3) -omega(2);
              omega(2)  -omega(3)  0        omega(1);
              omega(3)   omega(2) -omega(1)  0 ];

    qdot = 0.5 * Omega * q;
    q = q + qdot * dt;
    q = q / norm(q);

    % --- Accelerometer correction ---
    R = quat2rotm(q');
    g_body_est = R' * g_world;

    acc_meas = g_body_est; % ideal accel (gravity only)

    error = cross(g_body_est, acc_meas);
    gain = 0.5;

    omega_corrected = omega + gain * error;

    % Reintegrate with correction
    Omega = [ 0        -omega_corrected(1) -omega_corrected(2) -omega_corrected(3);
              omega_corrected(1)   0        omega_corrected(3) -omega_corrected(2);
              omega_corrected(2)  -omega_corrected(3)  0        omega_corrected(1);
              omega_corrected(3)   omega_corrected(2) -omega_corrected(1)  0 ];

    qdot = 0.5 * Omega * q;
    q = q + qdot * dt;
    q = q / norm(q);

    q_history(k,:) = q';

    %% ---- Visualization ----
    subplot(1,2,1)
    cla

    % World axes
    quiver3(0,0,0,1,0,0,'r','LineWidth',2)
    quiver3(0,0,0,0,1,0,'g','LineWidth',2)
    quiver3(0,0,0,0,0,1,'b','LineWidth',2)

    R = quat2rotm(q');
    bodyX = R(:,1);
    bodyY = R(:,2);
    bodyZ = R(:,3);

    % Body axes (dashed)
    quiver3(0,0,0,bodyX(1),bodyX(2),bodyX(3),'r--','LineWidth',2)
    quiver3(0,0,0,bodyY(1),bodyY(2),bodyY(3),'g--','LineWidth',2)
    quiver3(0,0,0,bodyZ(1),bodyZ(2),bodyZ(3),'b--','LineWidth',2)

    % Gravity vector in body frame
    quiver3(0,0,0,g_body_est(1),g_body_est(2),g_body_est(3), ...
        'k','LineWidth',2)

    title(sprintf('Time: %.2f s', t(k)))

    subplot(1,2,2)
    cla
    plot(t(1:k), q_history(1:k,1), 'LineWidth',2)
    plot(t(1:k), q_history(1:k,2), 'LineWidth',2)
    plot(t(1:k), q_history(1:k,3), 'LineWidth',2)
    plot(t(1:k), q_history(1:k,4), 'LineWidth',2)
    legend('w','x','y','z')
    xlim([0 T])
    ylim([-1 1])

    drawnow
end