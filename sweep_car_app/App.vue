<script>
	export default {
		onLaunch: function() {
			console.log('App Launch');
		},
		onShow: function() {
			console.log('App Show');
		},
		onHide: function() {
			console.log('App Hide');
		}
	}
</script>

<style>
	/* 每个页面公共css */
	page {
		background-color: #0f172a;
		font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif;
		color: #e2e8f0;
		box-sizing: border-box;
	}

	view, text, button, input {
		box-sizing: border-box;
	}
</style>
