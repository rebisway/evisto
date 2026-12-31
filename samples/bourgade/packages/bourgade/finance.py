"""Monthly municipal accounts and a fixed-term treasury loan."""

PRINCIPAL = 500
REPAYMENT = 550
INSTALLMENT = 55


class Finance:
    def __init__(self,saved):
        self.debt = saved.get("debt",0)
        self.ledger = list(saved.get("ledger",[]))[-12:]

    def save(self):
        return dict(debt=self.debt,ledger=self.ledger)

    def borrow(self,city):
        if self.debt:
            return False
        city.cash += PRINCIPAL
        self.debt = REPAYMENT
        return True

    def close_month(self,city,sales,services,transport):
        tax = city.population*city.tax//55
        repayment = min(self.debt,INSTALLMENT)
        self.debt -= repayment
        balance = tax+sales-services-transport-repayment
        self.ledger.append(dict(month=city.month,tax=tax,sales=sales,services=services,
                                transport=transport,repayment=repayment,balance=balance))
        self.ledger = self.ledger[-12:]
        return balance
