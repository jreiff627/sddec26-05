clc; clear; close all;

dt = 0.02; T = 8; t = 0:dt:T;
n = length(t);
acc_history = zeros(n,3);
%% Simulated gyro input (rad/s)
gyro = zeros(n,3);
gyro(:,3) = deg2rad(30);             % yaw
gyro(:,1) = deg2rad(15)*sin(0.5*t);  % pitch
gyro(:,2) = deg2rad(10)*sin(0.2*t);  % roll

%% Gravity
g_world = [0 0 -1]';

%% Initial quaternion
q = [1 0 0 0]';

%% Cube
cube = 0.5 * [
   -1 -1 -1;
    1 -1 -1;
    1  1 -1;
   -1  1 -1;
   -1 -1  1;
    1 -1  1;
    1  1  1;
   -1  1  1];
faces = [1 2 3 4;5 6 7 8;1 2 6 5;2 3 7 6;3 4 8 7;4 1 5 8];

axisLength = 1.2;

%% Figure & Axes Handles
fig = figure('Position',[50 50 1600 900]);

ax_cube = subplot(2,2,1);
axis(ax_cube,'equal'); grid(ax_cube,'on'); hold(ax_cube,'on')
xlim(ax_cube,[-1.5 1.5]); ylim(ax_cube,[-1.5 1.5]); zlim(ax_cube,[-1.5 1.5]);
view(ax_cube,3); xlabel(ax_cube,'X'); ylabel(ax_cube,'Y'); zlabel(ax_cube,'Z');

% World axes
quiver3(ax_cube,0,0,0, axisLength,0,0,'r','LineWidth',2)
quiver3(ax_cube,0,0,0, 0,axisLength,0,'g','LineWidth',2)
quiver3(ax_cube,0,0,0, 0,0,axisLength,'b','LineWidth',2)
text(ax_cube,axisLength,0,0,'  X_w','Color','r')
text(ax_cube,0,axisLength,0,'  Y_w','Color','g')
text(ax_cube,0,0,axisLength,'  Z_w','Color','b')

% Cube patch
cube_patch = patch(ax_cube,'Vertices',cube,'Faces',faces,'FaceColor',[0.2 0.6 1],'FaceAlpha',0.7);

% Body axes
bodyX_vec = quiver3(ax_cube,0,0,0,0,0,0,'r--','LineWidth',2);
bodyY_vec = quiver3(ax_cube,0,0,0,0,0,0,'g--','LineWidth',2);
bodyZ_vec = quiver3(ax_cube,0,0,0,0,0,0,'b--','LineWidth',2);

% Gravity vectors
g_est_vec = quiver3(ax_cube,0,0,0,0,0,0,'m','LineWidth',2);
g_meas_vec = quiver3(ax_cube,0,0,0,0,0,0,'k','LineWidth',2);

%% Quaternion plot
ax_quat = subplot(2,2,2); hold(ax_quat,'on'); grid(ax_quat,'on');
xlabel(ax_quat,'Time (s)'); ylabel(ax_quat,'Quaternion Components'); xlim([0 T]); ylim([-1 1])
q_lines = plot(ax_quat,t,zeros(n,4));
legend(ax_quat,'w','x','y','z')
q_history = zeros(n,4);

%% Gyro plot
ax_gyro = subplot(2,2,3); hold(ax_gyro,'on'); grid(ax_gyro,'on');
xlabel(ax_gyro,'Time (s)'); ylabel(ax_gyro,'Gyro (rad/s)'); xlim([0 T])
gyro_lines = plot(ax_gyro,t,zeros(n,3));
legend(ax_gyro,'gx','gy','gz')

%% Accel plot
ax_acc = subplot(2,2,4); hold(ax_acc,'on'); grid(ax_acc,'on');
xlabel(ax_acc,'Time (s)'); ylabel(ax_acc,'Accel (g)'); xlim([0 T])
acc_lines = plot(ax_acc,t,zeros(n,3));
legend(ax_acc,'ax','ay','az')

%% Main loop
for k = 1:n
    omega = gyro(k,:)';

    % Gyro update
    Omega = [0      -omega(1) -omega(2) -omega(3);
             omega(1) 0        omega(3) -omega(2);
             omega(2) -omega(3) 0        omega(1);
             omega(3) omega(2) -omega(1) 0];
    qdot = 0.5 * Omega * q;
    q = q + qdot*dt;
    q = q/norm(q);

    % Gravity
    R = quat2rotm(q');
    g_est = R' * g_world;
    g_meas = g_est; % ideal accelerometer
    acc_history(k,:) = g_meas';  % store current accel measurement

    % Correction
    error = cross(g_est,g_meas);
    gain = 0.5;
    omega_corr = omega + gain*error;
    Omega_corr = [0      -omega_corr(1) -omega_corr(2) -omega_corr(3);
                  omega_corr(1) 0      omega_corr(3) -omega_corr(2);
                  omega_corr(2) -omega_corr(3) 0      omega_corr(1);
                  omega_corr(3) omega_corr(2) -omega_corr(1) 0];
    qdot = 0.5 * Omega_corr * q;
    q = q + qdot*dt;
    q = q/norm(q);

    q_history(k,:) = q';

    %% Update cube & vectors
    rotatedCube = (R*cube')';
    set(cube_patch,'Vertices',rotatedCube)

    bodyX = R(:,1)*axisLength; bodyY = R(:,2)*axisLength; bodyZ = R(:,3)*axisLength;
    set(bodyX_vec,'UData',bodyX(1),'VData',bodyX(2),'WData',bodyX(3))
    set(bodyY_vec,'UData',bodyY(1),'VData',bodyY(2),'WData',bodyY(3))
    set(bodyZ_vec,'UData',bodyZ(1),'VData',bodyZ(2),'WData',bodyZ(3))
    set(g_est_vec,'UData',g_est(1),'VData',g_est(2),'WData',g_est(3))
    set(g_meas_vec,'UData',g_meas(1),'VData',g_meas(2),'WData',g_meas(3))

    %% Update quaternion plot
    for i=1:4
        set(q_lines(i),'YData',q_history(:,i))
    end

    %% Update gyro plot
    set(gyro_lines(1),'XData',t(1:k),'YData',gyro(1:k,1))
    set(gyro_lines(2),'XData',t(1:k),'YData',gyro(1:k,2))
    set(gyro_lines(3),'XData',t(1:k),'YData',gyro(1:k,3))

    %% Update accel plot
    set(acc_lines(1),'XData',t(1:k),'YData',acc_history(1:k,1))
    set(acc_lines(2),'XData',t(1:k),'YData',acc_history(1:k,2))
    set(acc_lines(3),'XData',t(1:k),'YData',acc_history(1:k,3))
    drawnow
end