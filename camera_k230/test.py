class MyNum:
    def __init__(self, num):
        self.num = num

    def show_num(self):
        print(self.num)

a = MyNum(1)
a.show_num()

class MyNum2(MyNum):
    def add(self, num):
        self.num += num

b = MyNum2(1)
b.add(1)
b.show_num()
