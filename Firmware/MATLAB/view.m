%% Simulate IMU Data and Apply Madgwick Filter

fs = 100;            % sampling frequency (Hz)
t = 0:1/fs:10;       % 10 seconds
N = length(t);

% Simulate some motion: roll oscillation, pitch oscillation
roll_true  = 10 * sin(2*pi*0.1*t);   % degrees
pitch_true = 5 * sin(2*pi*0.2*t);    % degrees
yaw_true   = 0 * t;                   % keep yaw 0 for simplicity

% Convert to radians for calculations
roll_true  = deg2rad(roll_true);
pitch_true = deg2rad(pitch_true);
yaw_true   = deg2rad(yaw_true);

% Simulate gyroscope (rad/s)
gyro_x = [0 diff(roll_true)*fs];   % roll rate
gyro_y = [0 diff(pitch_true)*fs];  % pitch rate
gyro_z = [0 diff(yaw_true)*fs];    % yaw rate

% Simulate accelerometer (m/s^2) assuming gravity only
g = 9.81;
acc_x = g * -sin(pitch_true);
acc_y = g * sin(roll_true).*cos(pitch_true);
acc_z = g * cos(roll_true).*cos(pitch_true);

%% Madgwick filter parameters
beta = 0.1; % filter gain

% Initialize quaternion
q = [1 0 0 0]; % w,x,y,z
quat_out = zeros(N,4);

%% Madgwick update loop (simplified)
for k = 1:N
    % Normalize accelerometer
    a = [acc_x(k), acc_y(k), acc_z(k)];
    a = a / norm(a);

    gx = gyro_x(k); gy = gyro_y(k); gz = gyro_z(k);

    q_dot = 0.5 * quatmultiply(q, [0 gx gy gz]);
    
    % Gradient descent correction
    f = [2*(q(2)*q(4)-q(1)*q(3)) - a(1);
         2*(q(1)*q(2)+q(3)*q(4)) - a(2);
         2*(0.5 - q(2)^2 - q(3)^2) - a(3)];
    J = [-2*q(3),  2*q(4), -2*q(1), 2*q(2);
          2*q(2),  2*q(1),  2*q(4), 2*q(3);
          0,      -4*q(2), -4*q(3), 0];
    step = (J'*f)';
    step = step / norm(step); % normalize step

    q = q + (-beta*step + q_dot)* (1/fs); % integrate
    q = q / norm(q); % normalize quaternion

    quat_out(k,:) = q;
end

%% Convert quaternion to Euler angles
eul = quat2eul(quat_out); % [yaw pitch roll]
roll_est  = rad2deg(eul(:,3));
pitch_est = rad2deg(eul(:,2));

%% Plot results
figure;
subplot(2,1,1); plot(t, rad2deg(roll_true), 'r', t, roll_est, 'b--');
xlabel('Time [s]'); ylabel('Roll [deg]');
legend('True','Estimated'); grid on;

subplot(2,1,2); plot(t, rad2deg(pitch_true), 'r', t, pitch_est, 'b--');
xlabel('Time [s]'); ylabel('Pitch [deg]');
legend('True','Estimated'); grid on;