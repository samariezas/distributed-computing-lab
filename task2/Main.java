public class Main {
    public static void main(String[] args) {
        System.out.println("Programa pradeda darba");
        TestThread.pradeti();
        System.out.println("Programa baigia darba.");
    }
}

class TestThread extends Thread {
    Barrier bendras;

    public TestThread(Barrier bendras) {
        this.bendras = bendras;
    }

    public void run() {
        System.out.println("Gija " + this + " paleista");
        for (int i = 0; i < 5; i++) {
            System.out.println("Gija " + this + ": pries ijungiant jungikli");
            bendras.turnOn();
            System.out.println("Gija " + this + ":      jungiklis ijungtas");
            try {
                Thread.sleep(10);
            } catch (InterruptedException exc) {
                System.out.println("Ivyko klaida " + exc);
            }
            System.out.println("Gija " + this + ":      pries isjungiant jungikli");
            bendras.turnOff();
            System.out.println("Gija " + this + ": jungiklis isjungtas");
        }
        System.out.println("Gija " + this + " baigia darba");
    }

    public static void pradeti() {
        Barrier bendras = new Barrier();
        try {
            Thread t1 = new TestThread(bendras);
            Thread t2 = new TestThread(bendras);
            t1.start();
            t2.start();
            t1.join();
            t2.join();
            System.out.println("main() baige darba.");
        } catch (InterruptedException exc) {
            System.out.println("Ivyko klaida " + exc);
        }
    }
}

class Barrier {
    boolean isOn = false;

    synchronized void turnOn() {
        while (isOn) {
            try {
                wait();
            } catch (InterruptedException exc) {
                System.out.println("Nutrauktas gijos darbas: " + exc);
                System.exit(4);
            }
        }
        isOn = true;
        notifyAll();
    }

    synchronized void turnOff() {
        while (!isOn) {
            try {
                wait();
            } catch (InterruptedException exc) {
                System.out.println("Nutrauktas gijos darbas: " + exc);
                System.exit(4);
            }
        }
        isOn = false;
        notifyAll();
    }
}
