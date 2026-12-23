<template>
	<view class="container">
		<!-- 1. 顶部连接状态栏 -->
		<view class="header-card">
			<view class="header-left">
				<view class="status-indicator" :class="connectionStatus"></view>
				<view class="header-info">
					<text class="title">STM32 MCU_B 遥控终端</text>
					<text class="subtitle">{{ brokerStatusText }}</text>
				</view>
			</view>
			<view class="header-actions">
				<button class="btn-sm btn-outline" @tap="switchPort">
					{{ channelLabel }}
				</button>
				<button class="btn-sm" :class="connectBtnClass" :disabled="isConnecting" @tap="toggleConnect">
					{{ connectBtnText }}
				</button>
			</view>
		</view>

		<!-- 2. 传感器实时监控看板 -->
		<view class="section-title">
			<text>实时遥测看板</text>
			<text class="last-time" v-if="lastReceiveTime">最后更新: {{ lastReceiveTime }}</text>
		</view>
		
		<view class="metrics-grid">
			<!-- 温度卡片 -->
			<view class="metric-card temp-card">
				<view class="metric-header">
					<text class="icon">🌡️</text>
					<text class="label">环境温度</text>
				</view>
				<view class="metric-value">
					<text class="num">{{ sensorData.temp !== null ? sensorData.temp.toFixed(1) : '--' }}</text>
					<text class="unit">℃</text>
				</view>
				<text class="metric-sub">DHT11 传感器</text>
			</view>

			<!-- 湿度卡片 -->
			<view class="metric-card humi-card">
				<view class="metric-header">
					<text class="icon">💧</text>
					<text class="label">环境湿度</text>
				</view>
				<view class="metric-value">
					<text class="num">{{ sensorData.humi !== null ? sensorData.humi.toFixed(1) : '--' }}</text>
					<text class="unit">%</text>
				</view>
				<text class="metric-sub">DHT11 传感器</text>
			</view>

			<!-- 烟雾卡片 -->
			<view class="metric-card smoke-card" :class="{ 'alarm-blink': isSmokeAlarm }">
				<view class="metric-header">
					<text class="icon">💨</text>
					<text class="label">烟雾浓度</text>
					<text class="alarm-tag" v-if="isSmokeAlarm">超标报警</text>
				</view>
				<view class="metric-value">
					<text class="num">{{ sensorData.smoke !== null ? sensorData.smoke.toFixed(1) : '--' }}</text>
					<text class="unit">PPM</text>
				</view>
				<text class="metric-sub">MQ-2 气体传感器</text>
			</view>

			<!-- RFID 卡片 -->
			<view class="metric-card rfid-card">
				<view class="metric-header">
					<text class="icon">🪪</text>
					<text class="label">RFID 卡号</text>
				</view>
				<view class="metric-value">
					<text class="card-id-text">{{ sensorData.card || '等待刷卡...' }}</text>
				</view>
				<text class="metric-sub">RC522 射频识别</text>
			</view>
		</view>

		<!-- 3. 车辆行驶与动作控制面板 -->
		<view class="section-title">
			<text>车辆运动控制</text>
			<text class="topic-info">下发主题: {{ publishTopic }}</text>
		</view>

		<view class="control-container">
			<!-- 十字方向轮盘 -->
			<view class="dpad-box">
				<view class="dpad-row">
					<button class="dpad-btn btn-up" hover-class="btn-hover" @tap="sendCmd('FORWARD')">
						<text class="arrow">▲</text>
						<text class="btn-txt">前进</text>
					</button>
				</view>
				<view class="dpad-row dpad-middle">
					<button class="dpad-btn btn-left" hover-class="btn-hover" @tap="sendCmd('LEFT')">
						<text class="arrow">◀</text>
						<text class="btn-txt">左转</text>
					</button>
					<button class="dpad-btn btn-stop" hover-class="btn-stop-hover" @tap="sendCmd('STOP')">
						<text class="stop-icon">■</text>
						<text class="btn-txt">急停</text>
					</button>
					<button class="dpad-btn btn-right" hover-class="btn-hover" @tap="sendCmd('RIGHT')">
						<text class="arrow">▶</text>
						<text class="btn-txt">右转</text>
					</button>
				</view>
				<view class="dpad-row">
					<button class="dpad-btn btn-down" hover-class="btn-hover" @tap="sendCmd('BACKWARD')">
						<text class="arrow">▼</text>
						<text class="btn-txt">后退</text>
					</button>
				</view>
			</view>

			<!-- 设备功能开关按键 -->
			<view class="action-grid">
				<button class="action-btn" :class="{ 'active-btn': isSweeping }" @tap="toggleSweep">
					<text class="action-icon">🧹</text>
					<text class="action-name">{{ isSweeping ? '停止清扫' : '启动清扫' }}</text>
					<text class="action-sub">{{ isSweeping ? '电机运转中' : '电机已休眠' }}</text>
				</button>
				<button class="action-btn" :class="{ 'active-btn': isBeepOn }" @tap="toggleBeep">
					<text class="action-icon">🔔</text>
					<text class="action-name">{{ isBeepOn ? '关闭蜂鸣器' : '测试蜂鸣器' }}</text>
					<text class="action-sub">{{ isBeepOn ? '蜂鸣器响' : '静音状态' }}</text>
				</button>
			</view>
		</view>

		<!-- 4. 自定义指令发送 -->
		<view class="section-title">
			<text>自定义指令交互</text>
		</view>
		<view class="custom-cmd-card">
			<view class="quick-tags">
				<text class="tag" v-for="tag in quickTags" :key="tag" @tap="customCmd = tag">{{ tag }}</text>
			</view>
			<view class="input-row">
				<input class="cmd-input" v-model="customCmd" placeholder="输入控制指令，如 FORWARD / LED_ON" />
				<button class="btn-send" @tap="sendCustomCmd">发送</button>
			</view>
		</view>

		<!-- 5. 实时通信报文终端日志 -->
		<view class="section-title">
			<text>通信报文日志 ({{ logList.length }})</text>
			<text class="clear-btn" @tap="clearLogs">清空日志</text>
		</view>
		<view class="terminal-card">
			<scroll-view class="terminal-scroll" scroll-y :scroll-top="scrollTop">
				<view class="log-item" v-for="(item, index) in logList" :key="index">
					<text class="log-time">{{ item.time }}</text>
					<text class="log-tag" :class="item.type === 'RX' ? 'rx-tag' : 'tx-tag'">[{{ item.type }}]</text>
					<text class="log-content">{{ item.text }}</text>
				</view>
				<view v-if="logList.length === 0" class="empty-log">
					<text>暂无通信报文记录...</text>
				</view>
			</scroll-view>
		</view>
	</view>
</template>

<script>
	// 引入打包好的 mqtt 驱动库（兼容 CommonJS / ES 模块）
	var mqtt = require('../../common/mqtt.min.js');
	if (mqtt && mqtt.default && typeof mqtt.connect !== 'function') {
		mqtt = mqtt.default;
	}

	export default {
		data() {
			return {
				// 通道选择：0: WSS 8084 (标准加密), 1: WS 8083 (标准明文), 2: 原生Socket 8083, 3: 原生Socket 8084
				channelIndex: 0,
				subscribeTopic: 'sweep_car_b/sensor',   // 订阅 MCU_B 传感器主题
				publishTopic: 'sweep_car_b/control',   // 下发 MCU_B 控制主题
				client: null,
				isConnected: false,
				isConnecting: false,

				// 接收到的传感器数据
				sensorData: {
					temp: null,
					humi: null,
					smoke: null,
					card: ''
				},
				lastReceiveTime: '',
				smokeAlarmThreshold: 100.0, // 烟雾告警 PPM 阈值

				// 控制状态
				isSweeping: false,
				isBeepOn: false,
				customCmd: '',
				quickTags: ['FORWARD', 'BACKWARD', 'STOP', 'START_SWEEP', 'STOP_SWEEP', 'BEEP_ON', 'BEEP_OFF'],

				// 终端日志
				logList: [],
				scrollTop: 0
			};
		},
		computed: {
			brokerUrl() {
				// #ifdef MP-WEIXIN
				// 微信小程序环境下，强制使用受微信安全机制支持的 wxs:// SSL 8084 端口
				return 'wxs://broker.emqx.io:8084/mqtt';
				// #endif
				// #ifndef MP-WEIXIN
				const urls = [
					'wss://broker.emqx.io:8084/mqtt', // 0: WSS SSL加密通道 (浏览器和手机App原生WebSocket)
					'ws://broker.emqx.io:8083/mqtt'   // 1: WS 明文通道
				];
				return urls[this.channelIndex] || urls[0];
				// #endif
			},
			channelLabel() {
				// #ifdef MP-WEIXIN
				return 'SSL:8084';
				// #endif
				// #ifndef MP-WEIXIN
				const labels = ['SSL:8084', 'TCP:8083'];
				return labels[this.channelIndex] || labels[0];
				// #endif
			},
			connectionStatus() {
				if (this.isConnected) return 'status-online';
				if (this.isConnecting) return 'status-connecting';
				return 'status-offline';
			},
			brokerStatusText() {
				if (this.isConnected) return `已连接 [${this.channelLabel}]`;
				if (this.isConnecting) return `正在握手连接 ${this.channelLabel}...`;
				return `未连接 [${this.channelLabel}]`;
			},
			connectBtnClass() {
				if (this.isConnected) return 'btn-danger';
				if (this.isConnecting) return 'btn-warning';
				return 'btn-primary';
			},
			connectBtnText() {
				if (this.isConnected) return '断开';
				if (this.isConnecting) return '连接中';
				return '连接';
			},
			isSmokeAlarm() {
				return this.sensorData.smoke !== null && this.sensorData.smoke >= this.smokeAlarmThreshold;
			}
		},
		onLoad() {
			// 页面加载完成后自动尝试建立 MQTT 连接
			this.connectMqtt();
		},
		onUnload() {
			// 页面销毁时安全断开连接
			if (this.client) {
				this.client.end(true);
			}
		},
		// 开启右上角“转发给朋友”功能
		onShareAppMessage() {
			return {
				title: 'STM32 清扫小车控制终端',
				path: '/pages/index/index'
			};
		},
		// 开启右上角“分享到朋友圈”功能
		onShareTimeline() {
			return {
				title: 'STM32 清扫小车控制终端'
			};
		},
		methods: {
			// 切换通道
			switchPort() {
				// #ifdef MP-WEIXIN
				uni.showToast({ title: '微信小程序强制要求 SSL 8084 加密通道', icon: 'none' });
				return;
				// #endif
				if (this.isConnecting) {
					uni.showToast({ title: '正在连接，请稍候再切换', icon: 'none' });
					return;
				}
				if (this.client) {
					try { this.client.end(true); } catch(e){}
					this.client = null;
				}
				this.isConnected = false;
				this.isConnecting = false;

				this.channelIndex = (this.channelIndex + 1) % 2;
				this.addLog('SYS', `切换至通道: ${this.channelLabel} (${this.brokerUrl})`);
				uni.showToast({ 
					title: `已切至 ${this.channelLabel}`, 
					icon: 'none',
					duration: 1500
				});
				setTimeout(() => {
					this.connectMqtt();
				}, 200);
			},

			// 切换连接 / 断开（防手抖与握手打断保护）
			toggleConnect() {
				if (this.isConnecting) {
					uni.showToast({ title: '正在握手连接中，请稍候...', icon: 'none' });
					return;
				}
				if (this.isConnected) {
					if (this.client) {
						try { this.client.end(true); } catch(e){}
						this.client = null;
					}
					this.isConnected = false;
					this.isConnecting = false;
					this.addLog('SYS', '用户主动断开连接');
				} else {
					this.connectMqtt();
				}
			},

			// 连接 MQTT Broker
			connectMqtt() {
				if (this.isConnected) return;
				if (this.client) {
					try { this.client.end(true); } catch(e){}
					this.client = null;
				}
				this.isConnecting = true;
				this.addLog('SYS', `正在连接 ${this.channelLabel}: ${this.brokerUrl}...`);

				const clientId = 'App_User_' + Math.random().toString(16).substr(2, 8);
				const options = {
					keepalive: 30,
					clientId: clientId,
					clean: true,
					connectTimeout: 8000,
					reconnectPeriod: 4000
				};

				try {
					this.client = mqtt.connect(this.brokerUrl, options);

					this.client.on('connect', () => {
						this.isConnected = true;
						this.isConnecting = false;
						this.addLog('SYS', `连接成功! 客户端ID: ${clientId}`);
						uni.showToast({ title: '连接成功!', icon: 'success' });

						// 订阅传感器上报主题
						this.client.subscribe(this.subscribeTopic, { qos: 0 }, (err) => {
							if (!err) {
								this.addLog('SYS', `成功订阅主题: ${this.subscribeTopic}`);
							} else {
								this.addLog('ERR', `订阅失败: ${err.message}`);
							}
						});
					});

					// 监听消息推送
					this.client.on('message', (topic, message) => {
						const payload = message.toString();
						this.addLog('RX', `[${topic}] ${payload}`);

						if (topic === this.subscribeTopic) {
							this.parseSensorPayload(payload);
						}
					});

					this.client.on('error', (err) => {
						const errDetail = err && err.message ? err.message : JSON.stringify(err);
						this.addLog('ERR', `MQTT错误: ${errDetail}`);
					});

					this.client.on('close', () => {
						if (this.isConnected) {
							this.addLog('SYS', '连接已关闭');
						}
						this.isConnected = false;
						this.isConnecting = false;
					});

					this.client.on('offline', () => {
						this.isConnected = false;
						this.isConnecting = false;
						this.addLog('SYS', `[${this.channelLabel}] 通道离线 (可点上方切换按钮换通道)`);
					});
				} catch (e) {
					this.isConnecting = false;
					this.isConnected = false;
					this.addLog('ERR', `连接异常: ${e.message}`);
				}
			},

			// 解析 MCU_B 上报的传感器数据
			parseSensorPayload(payload) {
				try {
					// 兼容 JSON 格式，如 {"temp":26.5,"humi":58.2,"smoke":12.3,"card":"E3A19B02"}
					const data = JSON.parse(payload);
					if (data.temp !== undefined) this.sensorData.temp = parseFloat(data.temp);
					if (data.humi !== undefined) this.sensorData.humi = parseFloat(data.humi);
					if (data.smoke !== undefined) this.sensorData.smoke = parseFloat(data.smoke);
					if (data.card !== undefined && data.card !== "") this.sensorData.card = data.card;

					const now = new Date();
					this.lastReceiveTime = `${this.pad(now.getHours())}:${this.pad(now.getMinutes())}:${this.pad(now.getSeconds())}`;
				} catch (e) {
					// 兼容非 JSON 文本解析
					this.addLog('WARN', `非标准JSON格式: ${payload}`);
				}
			},

			// 向 MCU_B 发送控制指令
			sendCmd(cmd) {
				if (!this.isConnected || !this.client) {
					uni.showToast({ title: '未连接服务器', icon: 'none' });
					return;
				}

				// 触发轻微按键震动反馈
				// #ifdef APP-PLUS || MP-WEIXIN
				uni.vibrateShort();
				// #endif

				this.client.publish(this.publishTopic, cmd, { qos: 0 }, (err) => {
					if (!err) {
						this.addLog('TX', `[${this.publishTopic}] ${cmd}`);
					} else {
						this.addLog('ERR', `发布失败: ${err.message}`);
					}
				});
			},

			// 清扫电机启停切换
			toggleSweep() {
				this.isSweeping = !this.isSweeping;
				const cmd = this.isSweeping ? 'START_SWEEP' : 'STOP_SWEEP';
				this.sendCmd(cmd);
			},

			// 蜂鸣器开关切换
			toggleBeep() {
				this.isBeepOn = !this.isBeepOn;
				const cmd = this.isBeepOn ? 'BEEP_ON' : 'BEEP_OFF';
				this.sendCmd(cmd);
			},

			// 发送自定义指令
			sendCustomCmd() {
				const cmd = this.customCmd.trim();
				if (!cmd) {
					uni.showToast({ title: '指令不能为空', icon: 'none' });
					return;
				}
				this.sendCmd(cmd);
			},

			// 添加终端日志
			addLog(type, text) {
				const now = new Date();
				const timeStr = `${this.pad(now.getHours())}:${this.pad(now.getMinutes())}:${this.pad(now.getSeconds())}`;
				this.logList.push({
					time: timeStr,
					type: type,
					text: text
				});
				// 最多保留 100 条日志，避免内存泄漏
				if (this.logList.length > 100) {
					this.logList.shift();
				}
				// 自动滚至最新
				this.$nextTick(() => {
					this.scrollTop = this.logList.length * 60;
				});
			},

			// 清空日志
			clearLogs() {
				this.logList = [];
			},

			pad(n) {
				return n < 10 ? '0' + n : n;
			}
		}
	};
</script>

<style scoped>
	.container {
		padding: 24rpx;
		background-color: #0f172a;
		min-height: 100vh;
	}

	/* 1. 顶部卡片 */
	.header-card {
		background: linear-gradient(135deg, #1e293b, #334155);
		border-radius: 20rpx;
		padding: 24rpx 28rpx;
		display: flex;
		flex-direction: row;
		justify-content: space-between;
		align-items: center;
		box-shadow: 0 8rpx 20rpx rgba(0, 0, 0, 0.3);
		margin-bottom: 28rpx;
	}
	.header-left {
		display: flex;
		flex-direction: row;
		align-items: center;
	}
	.status-indicator {
		width: 22rpx;
		height: 22rpx;
		border-radius: 50%;
		margin-right: 20rpx;
	}
	.status-online {
		background-color: #10b981;
		box-shadow: 0 0 14rpx #10b981;
	}
	.status-connecting {
		background-color: #f59e0b;
		box-shadow: 0 0 14rpx #f59e0b;
	}
	.status-offline {
		background-color: #ef4444;
	}
	.header-info {
		display: flex;
		flex-direction: column;
	}
	.title {
		font-size: 32rpx;
		font-weight: bold;
		color: #ffffff;
	}
	.subtitle {
		font-size: 22rpx;
		color: #94a3b8;
		margin-top: 4rpx;
	}
	.header-actions {
		display: flex;
		flex-direction: row;
		align-items: center;
	}
	.btn-sm {
		font-size: 22rpx;
		padding: 6rpx 20rpx;
		border-radius: 30rpx;
		line-height: 2;
	}
	.btn-outline {
		background-color: transparent;
		border: 1px solid #38bdf8;
		color: #38bdf8;
		margin-right: 12rpx;
	}
	.btn-primary {
		background-color: #06b6d4;
		color: #ffffff;
	}
	.btn-warning {
		background-color: #f59e0b;
		color: #ffffff;
		opacity: 0.9;
	}
	.btn-danger {
		background-color: #ef4444;
		color: #ffffff;
	}

	/* 区块标题 */
	.section-title {
		display: flex;
		flex-direction: row;
		justify-content: space-between;
		align-items: center;
		font-size: 28rpx;
		font-weight: 600;
		color: #cbd5e1;
		margin: 20rpx 8rpx 14rpx 8rpx;
	}
	.last-time {
		font-size: 22rpx;
		color: #64748b;
	}
	.topic-info {
		font-size: 20rpx;
		color: #06b6d4;
	}
	.clear-btn {
		font-size: 24rpx;
		color: #94a3b8;
	}

	/* 2. 传感器看板网格 */
	.metrics-grid {
		display: grid;
		grid-template-columns: 1fr 1fr;
		gap: 20rpx;
		margin-bottom: 28rpx;
	}
	.metric-card {
		background-color: #1e293b;
		border-radius: 18rpx;
		padding: 22rpx;
		border: 1px solid #334155;
		display: flex;
		flex-direction: column;
	}
	.metric-header {
		display: flex;
		flex-direction: row;
		align-items: center;
		margin-bottom: 12rpx;
	}
	.metric-header .icon {
		font-size: 28rpx;
		margin-right: 10rpx;
	}
	.metric-header .label {
		font-size: 24rpx;
		color: #94a3b8;
		flex: 1;
	}
	.alarm-tag {
		background-color: #ef4444;
		color: #ffffff;
		font-size: 18rpx;
		padding: 2rpx 8rpx;
		border-radius: 8rpx;
	}
	.metric-value {
		display: flex;
		flex-direction: row;
		align-items: baseline;
		margin: 6rpx 0;
	}
	.metric-value .num {
		font-size: 46rpx;
		font-weight: bold;
		color: #ffffff;
	}
	.metric-value .unit {
		font-size: 24rpx;
		color: #94a3b8;
		margin-left: 8rpx;
	}
	.card-id-text {
		font-size: 28rpx;
		font-weight: bold;
		color: #38bdf8;
		word-break: break-all;
	}
	.metric-sub {
		font-size: 20rpx;
		color: #64748b;
		margin-top: 6rpx;
	}
	.alarm-blink {
		border-color: #ef4444;
		box-shadow: 0 0 16rpx rgba(239, 68, 68, 0.4);
	}

	/* 3. 控制面板 */
	.control-container {
		background-color: #1e293b;
		border-radius: 20rpx;
		padding: 30rpx 20rpx;
		margin-bottom: 28rpx;
		border: 1px solid #334155;
	}
	.dpad-box {
		display: flex;
		flex-direction: column;
		align-items: center;
		margin-bottom: 30rpx;
	}
	.dpad-row {
		display: flex;
		flex-direction: row;
		justify-content: center;
		align-items: center;
	}
	.dpad-middle {
		margin: 14rpx 0;
	}
	.dpad-btn {
		width: 140rpx;
		height: 140rpx;
		border-radius: 20rpx;
		background-color: #334155;
		display: flex;
		flex-direction: column;
		justify-content: center;
		align-items: center;
		border: 1px solid #475569;
		margin: 0 10rpx;
		padding: 0;
	}
	.btn-hover {
		background-color: #0284c7;
		transform: scale(0.96);
	}
	.btn-stop {
		background-color: #b91c1c;
		border-color: #ef4444;
	}
	.btn-stop-hover {
		background-color: #dc2626;
		transform: scale(0.96);
	}
	.arrow {
		font-size: 38rpx;
		color: #38bdf8;
		line-height: 1;
	}
	.stop-icon {
		font-size: 36rpx;
		color: #ffffff;
		line-height: 1;
	}
	.btn-txt {
		font-size: 22rpx;
		color: #e2e8f0;
		margin-top: 6rpx;
		line-height: 1;
	}
	.btn-stop .btn-txt {
		color: #ffffff;
		font-weight: bold;
	}

	/* 动作按键组 */
	.action-grid {
		display: grid;
		grid-template-columns: 1fr 1fr;
		gap: 20rpx;
		border-top: 1px dashed #334155;
		padding-top: 24rpx;
	}
	.action-btn {
		background-color: #0f172a;
		border: 1px solid #334155;
		border-radius: 16rpx;
		padding: 20rpx;
		display: flex;
		flex-direction: column;
		align-items: center;
		justify-content: center;
		line-height: 1.4;
	}
	.action-icon {
		font-size: 40rpx;
		margin-bottom: 6rpx;
	}
	.action-name {
		font-size: 26rpx;
		font-weight: bold;
		color: #e2e8f0;
	}
	.action-sub {
		font-size: 20rpx;
		color: #64748b;
	}
	.active-btn {
		background-color: #047857;
		border-color: #10b981;
	}

	/* 4. 自定义指令输入 */
	.custom-cmd-card {
		background-color: #1e293b;
		border-radius: 20rpx;
		padding: 22rpx;
		border: 1px solid #334155;
		margin-bottom: 28rpx;
	}
	.quick-tags {
		display: flex;
		flex-wrap: wrap;
		gap: 12rpx;
		margin-bottom: 16rpx;
	}
	.tag {
		background-color: #334155;
		color: #38bdf8;
		font-size: 20rpx;
		padding: 6rpx 14rpx;
		border-radius: 8rpx;
	}
	.input-row {
		display: flex;
		flex-direction: row;
		align-items: center;
		gap: 14rpx;
	}
	.cmd-input {
		flex: 1;
		background-color: #0f172a;
		border: 1px solid #475569;
		border-radius: 12rpx;
		height: 72rpx;
		padding: 0 16rpx;
		color: #ffffff;
		font-size: 24rpx;
	}
	.btn-send {
		background-color: #0284c7;
		color: #ffffff;
		font-size: 26rpx;
		padding: 0 30rpx;
		height: 72rpx;
		line-height: 72rpx;
		border-radius: 12rpx;
	}

	/* 5. 终端日志 */
	.terminal-card {
		background-color: #030712;
		border-radius: 18rpx;
		padding: 16rpx;
		border: 1px solid #1f2937;
		height: 340rpx;
	}
	.terminal-scroll {
		height: 100%;
	}
	.log-item {
		font-size: 20rpx;
		font-family: monospace;
		line-height: 1.6;
		margin-bottom: 6rpx;
		word-break: break-all;
	}
	.log-time {
		color: #6b7280;
		margin-right: 10rpx;
	}
	.log-tag {
		font-weight: bold;
		margin-right: 10rpx;
	}
	.rx-tag {
		color: #10b981;
	}
	.tx-tag {
		color: #38bdf8;
	}
	.log-content {
		color: #e5e7eb;
	}
	.empty-log {
		text-align: center;
		color: #4b5563;
		font-size: 22rpx;
		padding-top: 120rpx;
	}
</style>
